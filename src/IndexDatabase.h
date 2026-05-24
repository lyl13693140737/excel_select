#pragma once

#include <QSqlDatabase>
#include <QString>
#include <QStringList>
#include <QSet>
#include <QVector>

struct CellToken
{
    int columnNumber = 0;
    QString text;
};

struct IndexRow
{
    qint64 fileId = 0;
    QString sheetName;
    int rowNumber = 0;
    QString rowText;
    QVector<CellToken> tokens;
};

enum class SearchMode
{
    Exact,
    Contains
};

struct SearchResult
{
    QString filePath;
    QString fileName;
    QString sheetName;
    int rowNumber = 0;
    int columnNumber = 0;
    QString cellText;
    QString rowText;
    QString normalizedText;
    int score = 0;
};

struct IndexedFile
{
    qint64 id = 0;
    QString path;
    qint64 size = 0;
    qint64 modifiedTime = 0;
};

class IndexDatabase
{
public:
    IndexDatabase();
    ~IndexDatabase();

    bool open(const QString &path);
    bool openInMemory();
    QString databasePath() const;
    bool recreateSchema();
    bool clear();
    bool saveIndexedDirectories(const QStringList &directories);
    QStringList indexedDirectories() const;
    int indexedFileCount() const;
    bool beginTransaction();
    bool commitTransaction();
    bool rollbackTransaction();
    bool removeFileRows(qint64 fileId);
    bool deleteFile(qint64 fileId);
    bool isFileCurrent(const QString &path, qint64 size, qint64 modifiedTime) const;
    QVector<IndexedFile> indexedFiles() const;
    qint64 upsertFile(const QString &path, const QString &name, qint64 size, qint64 modifiedTime);
    bool addRow(const IndexRow &row);
    bool addRows(const QVector<IndexRow> &rows);
    QVector<SearchResult> search(const QString &query, SearchMode mode, int limit = 500) const;
    QString lastError() const;

private:
    bool exec(const QString &sql);
    QString likePattern(const QString &value) const;

    QString m_connectionName;
    QSqlDatabase m_db;
    QString m_databasePath;
    QString m_lastError;
};
