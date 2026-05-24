#pragma once

#include "SpreadsheetTypes.h"

#include <QHash>
#include <QString>
#include <QVector>

class XlsxReader
{
public:
    static QVector<SpreadsheetRow> readFile(const QString &filePath, QString *errorMessage = nullptr);

private:
    struct SheetInfo
    {
        QString name;
        QString relationshipId;
        QString path;
    };

    static bool extractArchive(const QString &filePath, const QString &destinationPath, QString *errorMessage);
    static QVector<QString> readSharedStrings(const QString &rootPath, QString *errorMessage);
    static QVector<SheetInfo> readSheets(const QString &rootPath, QString *errorMessage);
    static QHash<QString, QString> readWorkbookRelationships(const QString &rootPath, QString *errorMessage);
    static QVector<SpreadsheetRow> readSheetRows(const QString &sheetPath, const QString &sheetName, const QVector<QString> &sharedStrings, QString *errorMessage);
    static int columnIndexFromCellRef(const QString &cellRef);
};
