#include "CatalogScanner.h"

#include "CsvReader.h"
#include "XlsxReader.h"

#include <QDateTime>
#include <QDirIterator>
#include <QFileInfo>
#include <QSet>

CatalogScanner::CatalogScanner(IndexDatabase *database, QObject *parent)
    : QObject(parent)
    , m_database(database)
{
}

bool CatalogScanner::scanDirectories(const QStringList &directories, QString *errorMessage)
{
    m_lastSummary = {};
    if (!m_database) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("索引数据库未初始化");
        }
        return false;
    }

    QStringList files;
    QSet<QString> currentPaths;
    for (const QString &directory : directories) {
        QDirIterator iterator(directory, QStringList{QStringLiteral("*.xlsx"), QStringLiteral("*.csv")},
                              QDir::Files, QDirIterator::Subdirectories);
        while (iterator.hasNext()) {
            const QFileInfo info(iterator.next());
            if (info.fileName().startsWith(QStringLiteral("~$"))) {
                continue;
            }

            const QString path = info.absoluteFilePath();
            files.append(path);
            currentPaths.insert(path);
        }
    }
    m_lastSummary.discoveredFiles = files.size();

    for (const IndexedFile &indexedFile : m_database->indexedFiles()) {
        if (currentPaths.contains(indexedFile.path)) {
            continue;
        }

        if (!m_database->beginTransaction()) {
            if (errorMessage) {
                *errorMessage = m_database->lastError();
            }
            return false;
        }

        if (!m_database->deleteFile(indexedFile.id) || !m_database->commitTransaction()) {
            m_database->rollbackTransaction();
            if (errorMessage) {
                *errorMessage = m_database->lastError();
            }
            return false;
        }
        ++m_lastSummary.deletedFiles;
    }

    QStringList warnings;
    for (int i = 0; i < files.size(); ++i) {
        const QString filePath = files.at(i);
        emit progressChanged(i + 1, files.size(), filePath);

        const QFileInfo info(filePath);
        if (m_database->isFileCurrent(filePath, info.size(), info.lastModified().toSecsSinceEpoch())) {
            ++m_lastSummary.skippedFiles;
            continue;
        }

        QString fileError;
        if (!indexFile(filePath, &fileError)) {
            ++m_lastSummary.failedFiles;
            warnings.append(QStringLiteral("%1：%2").arg(QFileInfo(filePath).fileName(), fileError));
            continue;
        }
        ++m_lastSummary.indexedFiles;
    }

    if (errorMessage) {
        *errorMessage = warnings.join(QLatin1Char('\n'));
    }
    return true;
}

ScanSummary CatalogScanner::lastSummary() const
{
    return m_lastSummary;
}

bool CatalogScanner::indexFile(const QString &filePath, QString *errorMessage)
{
    const QFileInfo info(filePath);
    QVector<SpreadsheetRow> rows;
    const QString suffix = info.suffix().toLower();
    QString parseError;

    if (suffix == QStringLiteral("csv")) {
        rows = rowsFromCsv(filePath, &parseError);
    } else if (suffix == QStringLiteral("xlsx")) {
        rows = XlsxReader::readFile(filePath, &parseError);
    }

    if (!parseError.isEmpty()) {
        if (errorMessage) {
            *errorMessage = parseError;
        }
        return false;
    }

    return indexRows(filePath, rows, errorMessage);
}

bool CatalogScanner::indexRows(const QString &filePath, const QVector<SpreadsheetRow> &rows, QString *errorMessage)
{
    const QFileInfo info(filePath);
    if (!m_database->beginTransaction()) {
        if (errorMessage) {
            *errorMessage = m_database->lastError();
        }
        return false;
    }

    const qint64 fileId = m_database->upsertFile(info.absoluteFilePath(), info.fileName(), info.size(), info.lastModified().toSecsSinceEpoch());
    if (fileId <= 0) {
        m_database->rollbackTransaction();
        if (errorMessage) {
            *errorMessage = m_database->lastError();
        }
        return false;
    }

    if (!m_database->removeFileRows(fileId)) {
        m_database->rollbackTransaction();
        if (errorMessage) {
            *errorMessage = m_database->lastError();
        }
        return false;
    }

    QVector<IndexRow> indexRows;
    indexRows.reserve(rows.size());
    for (const SpreadsheetRow &sheetRow : rows) {
        IndexRow indexRow;
        indexRow.fileId = fileId;
        indexRow.sheetName = sheetRow.sheetName;
        indexRow.rowNumber = sheetRow.rowNumber;
        indexRow.rowText = sheetRow.cells.join(QStringLiteral(" | "));

        for (int i = 0; i < sheetRow.cells.size(); ++i) {
            if (!sheetRow.cells.at(i).trimmed().isEmpty()) {
                indexRow.tokens.append(CellToken{i + 1, sheetRow.cells.at(i)});
            }
        }

        indexRows.append(indexRow);
    }

    if (!m_database->addRows(indexRows) || !m_database->commitTransaction()) {
        m_database->rollbackTransaction();
        if (errorMessage) {
            *errorMessage = m_database->lastError();
        }
        return false;
    }

    return true;
}

QVector<SpreadsheetRow> CatalogScanner::rowsFromCsv(const QString &filePath, QString *errorMessage) const
{
    const QVector<QStringList> csvRows = CsvReader::parseFile(filePath, errorMessage);
    QVector<SpreadsheetRow> rows;
    rows.reserve(csvRows.size());

    for (int i = 0; i < csvRows.size(); ++i) {
        SpreadsheetRow row;
        row.sheetName = QStringLiteral("CSV");
        row.rowNumber = i + 1;
        row.cells = csvRows.at(i);
        rows.append(row);
    }

    return rows;
}
