#include "IndexDatabase.h"

#include "OemNormalizer.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QVariant>
#include <QUuid>
#include <algorithm>

IndexDatabase::IndexDatabase()
    : m_connectionName(QStringLiteral("oemfinder_%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces)))
{
}

IndexDatabase::~IndexDatabase()
{
    if (m_db.isValid()) {
        m_db.close();
    }
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool IndexDatabase::open(const QString &path)
{
    m_databasePath = path;
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_db.setDatabaseName(path);
    if (!m_db.open()) {
        m_lastError = m_db.lastError().text();
        return false;
    }
    exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    exec(QStringLiteral("PRAGMA journal_mode = WAL"));
    exec(QStringLiteral("PRAGMA synchronous = NORMAL"));
    return recreateSchema();
}

bool IndexDatabase::openInMemory()
{
    m_databasePath = QStringLiteral(":memory:");
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_db.setDatabaseName(QStringLiteral(":memory:"));
    if (!m_db.open()) {
        m_lastError = m_db.lastError().text();
        return false;
    }
    exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    return true;
}

QString IndexDatabase::databasePath() const
{
    return m_databasePath;
}

bool IndexDatabase::recreateSchema()
{
    return exec(QStringLiteral("CREATE TABLE IF NOT EXISTS files ("
                               "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                               "path TEXT NOT NULL UNIQUE,"
                               "name TEXT NOT NULL,"
                               "size INTEGER NOT NULL,"
                               "modified_time INTEGER NOT NULL)"))
        && exec(QStringLiteral("CREATE TABLE IF NOT EXISTS rows ("
                               "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                               "file_id INTEGER NOT NULL,"
                               "sheet_name TEXT NOT NULL,"
                               "row_number INTEGER NOT NULL,"
                               "row_text TEXT NOT NULL,"
                               "FOREIGN KEY(file_id) REFERENCES files(id) ON DELETE CASCADE)"))
        && exec(QStringLiteral("CREATE TABLE IF NOT EXISTS tokens ("
                               "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                               "row_id INTEGER NOT NULL,"
                               "column_number INTEGER NOT NULL,"
                               "cell_text TEXT NOT NULL,"
                               "normalized_text TEXT NOT NULL,"
                               "FOREIGN KEY(row_id) REFERENCES rows(id) ON DELETE CASCADE)"))
        && exec(QStringLiteral("CREATE TABLE IF NOT EXISTS indexed_directories ("
                               "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                               "path TEXT NOT NULL UNIQUE,"
                               "sort_order INTEGER NOT NULL)"))
        && exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_tokens_normalized ON tokens(normalized_text)"))
        && exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_rows_file ON rows(file_id)"));
}

bool IndexDatabase::clear()
{
    return exec(QStringLiteral("DELETE FROM tokens"))
        && exec(QStringLiteral("DELETE FROM rows"))
        && exec(QStringLiteral("DELETE FROM files"));
}

bool IndexDatabase::saveIndexedDirectories(const QStringList &directories)
{
    if (!beginTransaction()) {
        return false;
    }

    if (!exec(QStringLiteral("DELETE FROM indexed_directories"))) {
        rollbackTransaction();
        return false;
    }

    QSqlQuery query(m_db);
    if (!query.prepare(QStringLiteral("INSERT INTO indexed_directories(path, sort_order) VALUES(?, ?)"))) {
        m_lastError = query.lastError().text();
        rollbackTransaction();
        return false;
    }

    for (int i = 0; i < directories.size(); ++i) {
        query.bindValue(0, directories.at(i));
        query.bindValue(1, i);
        if (!query.exec()) {
            m_lastError = query.lastError().text();
            rollbackTransaction();
            return false;
        }
    }

    return commitTransaction();
}

QStringList IndexDatabase::indexedDirectories() const
{
    QSqlQuery query(m_db);
    QStringList directories;
    if (!query.exec(QStringLiteral("SELECT path FROM indexed_directories ORDER BY sort_order, id"))) {
        return directories;
    }

    while (query.next()) {
        directories.append(query.value(0).toString());
    }

    return directories;
}

int IndexDatabase::indexedFileCount() const
{
    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM files")) || !query.next()) {
        return 0;
    }

    return query.value(0).toInt();
}

bool IndexDatabase::beginTransaction()
{
    if (!m_db.transaction()) {
        m_lastError = m_db.lastError().text();
        return false;
    }
    return true;
}

bool IndexDatabase::commitTransaction()
{
    if (!m_db.commit()) {
        m_lastError = m_db.lastError().text();
        return false;
    }
    return true;
}

bool IndexDatabase::rollbackTransaction()
{
    if (!m_db.rollback()) {
        m_lastError = m_db.lastError().text();
        return false;
    }
    return true;
}

bool IndexDatabase::removeFileRows(qint64 fileId)
{
    QSqlQuery tokenQuery(m_db);
    tokenQuery.prepare(QStringLiteral("DELETE FROM tokens WHERE row_id IN (SELECT id FROM rows WHERE file_id = ?)"));
    tokenQuery.addBindValue(fileId);
    if (!tokenQuery.exec()) {
        m_lastError = tokenQuery.lastError().text();
        return false;
    }

    QSqlQuery rowQuery(m_db);
    rowQuery.prepare(QStringLiteral("DELETE FROM rows WHERE file_id = ?"));
    rowQuery.addBindValue(fileId);
    if (!rowQuery.exec()) {
        m_lastError = rowQuery.lastError().text();
        return false;
    }

    return true;
}

bool IndexDatabase::deleteFile(qint64 fileId)
{
    if (!removeFileRows(fileId)) {
        return false;
    }

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("DELETE FROM files WHERE id = ?"));
    query.addBindValue(fileId);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return false;
    }

    return true;
}

bool IndexDatabase::isFileCurrent(const QString &path, qint64 size, qint64 modifiedTime) const
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("SELECT size, modified_time FROM files WHERE path = ?"));
    query.addBindValue(path);
    if (!query.exec() || !query.next()) {
        return false;
    }

    return query.value(0).toLongLong() == size
        && query.value(1).toLongLong() == modifiedTime;
}

QVector<IndexedFile> IndexDatabase::indexedFiles() const
{
    QSqlQuery query(m_db);
    QVector<IndexedFile> files;
    if (!query.exec(QStringLiteral("SELECT id, path, size, modified_time FROM files"))) {
        return files;
    }

    while (query.next()) {
        IndexedFile file;
        file.id = query.value(0).toLongLong();
        file.path = query.value(1).toString();
        file.size = query.value(2).toLongLong();
        file.modifiedTime = query.value(3).toLongLong();
        files.append(file);
    }

    return files;
}

qint64 IndexDatabase::upsertFile(const QString &path, const QString &name, qint64 size, qint64 modifiedTime)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("INSERT INTO files(path, name, size, modified_time) "
                                 "VALUES(?, ?, ?, ?) "
                                 "ON CONFLICT(path) DO UPDATE SET "
                                 "name = excluded.name, size = excluded.size, modified_time = excluded.modified_time"));
    query.addBindValue(path);
    query.addBindValue(name);
    query.addBindValue(size);
    query.addBindValue(modifiedTime);

    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return -1;
    }

    QSqlQuery select(m_db);
    select.prepare(QStringLiteral("SELECT id FROM files WHERE path = ?"));
    select.addBindValue(path);
    if (!select.exec() || !select.next()) {
        m_lastError = select.lastError().text();
        return -1;
    }

    return select.value(0).toLongLong();
}

bool IndexDatabase::addRow(const IndexRow &row)
{
    QSqlQuery rowQuery(m_db);
    rowQuery.prepare(QStringLiteral("INSERT INTO rows(file_id, sheet_name, row_number, row_text) VALUES(?, ?, ?, ?)"));
    rowQuery.bindValue(0, row.fileId);
    rowQuery.bindValue(1, row.sheetName);
    rowQuery.bindValue(2, row.rowNumber);
    rowQuery.bindValue(3, row.rowText);
    if (!rowQuery.exec()) {
        m_lastError = rowQuery.lastError().text();
        return false;
    }

    const qint64 rowId = rowQuery.lastInsertId().toLongLong();
    QSqlQuery tokenQuery(m_db);
    tokenQuery.prepare(QStringLiteral("INSERT INTO tokens(row_id, column_number, cell_text, normalized_text) VALUES(?, ?, ?, ?)"));

    for (const CellToken &token : row.tokens) {
        const QString normalized = OemNormalizer::normalize(token.text);
        if (normalized.isEmpty()) {
            continue;
        }

        tokenQuery.bindValue(0, rowId);
        tokenQuery.bindValue(1, token.columnNumber);
        tokenQuery.bindValue(2, token.text);
        tokenQuery.bindValue(3, normalized);
        if (!tokenQuery.exec()) {
            m_lastError = tokenQuery.lastError().text();
            return false;
        }
    }

    return true;
}

bool IndexDatabase::addRows(const QVector<IndexRow> &rows)
{
    QSqlQuery rowQuery(m_db);
    if (!rowQuery.prepare(QStringLiteral("INSERT INTO rows(file_id, sheet_name, row_number, row_text) VALUES(?, ?, ?, ?)"))) {
        m_lastError = rowQuery.lastError().text();
        return false;
    }

    QSqlQuery tokenQuery(m_db);
    if (!tokenQuery.prepare(QStringLiteral("INSERT INTO tokens(row_id, column_number, cell_text, normalized_text) VALUES(?, ?, ?, ?)"))) {
        m_lastError = tokenQuery.lastError().text();
        return false;
    }

    for (const IndexRow &row : rows) {
        rowQuery.bindValue(0, row.fileId);
        rowQuery.bindValue(1, row.sheetName);
        rowQuery.bindValue(2, row.rowNumber);
        rowQuery.bindValue(3, row.rowText);
        if (!rowQuery.exec()) {
            m_lastError = rowQuery.lastError().text();
            return false;
        }

        const qint64 rowId = rowQuery.lastInsertId().toLongLong();
        for (const CellToken &token : row.tokens) {
            const QString normalized = OemNormalizer::normalize(token.text);
            if (normalized.isEmpty()) {
                continue;
            }

            tokenQuery.bindValue(0, rowId);
            tokenQuery.bindValue(1, token.columnNumber);
            tokenQuery.bindValue(2, token.text);
            tokenQuery.bindValue(3, normalized);
            if (!tokenQuery.exec()) {
                m_lastError = tokenQuery.lastError().text();
                return false;
            }
        }
    }

    return true;
}

QVector<SearchResult> IndexDatabase::search(const QString &query, SearchMode mode, int limit) const
{
    const QString normalized = OemNormalizer::normalize(query);
    if (normalized.isEmpty()) {
        return {};
    }

    QSqlQuery sql(m_db);
    const QString predicate = mode == SearchMode::Exact
        ? QStringLiteral("t.normalized_text = ?")
        : QStringLiteral("t.normalized_text LIKE ? ESCAPE '\\'");

    sql.prepare(QStringLiteral("SELECT f.path, f.name, r.sheet_name, r.row_number, "
                               "t.column_number, t.cell_text, r.row_text, t.normalized_text "
                               "FROM tokens t "
                               "JOIN rows r ON r.id = t.row_id "
                               "JOIN files f ON f.id = r.file_id "
                               "WHERE %1 "
                               "LIMIT ?").arg(predicate));

    sql.addBindValue(mode == SearchMode::Exact ? normalized : likePattern(normalized));
    sql.addBindValue(limit);

    QVector<SearchResult> results;
    if (!sql.exec()) {
        return results;
    }

    while (sql.next()) {
        SearchResult result;
        result.filePath = sql.value(0).toString();
        result.fileName = sql.value(1).toString();
        result.sheetName = sql.value(2).toString();
        result.rowNumber = sql.value(3).toInt();
        result.columnNumber = sql.value(4).toInt();
        result.cellText = sql.value(5).toString();
        result.rowText = sql.value(6).toString();
        result.normalizedText = sql.value(7).toString();
        result.score = result.normalizedText == normalized ? 100
            : result.normalizedText.startsWith(normalized) ? 80
            : 60;
        results.append(result);
    }

    std::sort(results.begin(), results.end(), [](const SearchResult &a, const SearchResult &b) {
        if (a.score != b.score) {
            return a.score > b.score;
        }
        if (a.fileName != b.fileName) {
            return a.fileName < b.fileName;
        }
        return a.rowNumber < b.rowNumber;
    });

    return results;
}

QString IndexDatabase::lastError() const
{
    return m_lastError;
}

bool IndexDatabase::exec(const QString &sql)
{
    QSqlQuery query(m_db);
    if (!query.exec(sql)) {
        m_lastError = query.lastError().text();
        return false;
    }
    return true;
}

QString IndexDatabase::likePattern(const QString &value) const
{
    QString escaped = value;
    escaped.replace(QStringLiteral("\\"), QStringLiteral("\\\\"));
    escaped.replace(QStringLiteral("%"), QStringLiteral("\\%"));
    escaped.replace(QStringLiteral("_"), QStringLiteral("\\_"));
    return QStringLiteral("%%1%").arg(escaped);
}
