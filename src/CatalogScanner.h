#pragma once

#include "IndexDatabase.h"
#include "SpreadsheetTypes.h"

#include <QObject>
#include <QMetaType>
#include <QStringList>

struct ScanSummary
{
    int discoveredFiles = 0;
    int indexedFiles = 0;
    int skippedFiles = 0;
    int failedFiles = 0;
    int deletedFiles = 0;
};

Q_DECLARE_METATYPE(ScanSummary)

class CatalogScanner : public QObject
{
    Q_OBJECT

public:
    explicit CatalogScanner(IndexDatabase *database, QObject *parent = nullptr);

    bool scanDirectories(const QStringList &directories, QString *errorMessage = nullptr);
    ScanSummary lastSummary() const;

signals:
    void progressChanged(int current, int total, const QString &filePath);

private:
    bool indexFile(const QString &filePath, QString *errorMessage);
    bool indexRows(const QString &filePath, const QVector<SpreadsheetRow> &rows, QString *errorMessage);
    QVector<SpreadsheetRow> rowsFromCsv(const QString &filePath, QString *errorMessage) const;

    IndexDatabase *m_database = nullptr;
    ScanSummary m_lastSummary;
};
