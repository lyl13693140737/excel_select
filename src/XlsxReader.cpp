#include "XlsxReader.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QXmlStreamReader>

static QString powerShellQuote(QString value)
{
    value.replace(QStringLiteral("'"), QStringLiteral("''"));
    return QStringLiteral("'%1'").arg(value);
}

QVector<SpreadsheetRow> XlsxReader::readFile(const QString &filePath, QString *errorMessage)
{
    QTemporaryDir tempDir;
    if (!tempDir.isValid()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("无法创建临时目录");
        }
        return {};
    }

    if (!extractArchive(filePath, tempDir.path(), errorMessage)) {
        return {};
    }

    const QVector<QString> sharedStrings = readSharedStrings(tempDir.path(), errorMessage);
    const QVector<SheetInfo> sheets = readSheets(tempDir.path(), errorMessage);
    if (sheets.isEmpty()) {
        return {};
    }

    QVector<SpreadsheetRow> allRows;
    for (const SheetInfo &sheet : sheets) {
        const QString sheetPath = QDir(tempDir.path()).filePath(QStringLiteral("xl/%1").arg(sheet.path));
        QVector<SpreadsheetRow> rows = readSheetRows(sheetPath, sheet.name, sharedStrings, errorMessage);
        allRows += rows;
    }

    return allRows;
}

bool XlsxReader::extractArchive(const QString &filePath, const QString &destinationPath, QString *errorMessage)
{
    const QString zipPath = QDir(destinationPath).filePath(QStringLiteral("workbook.zip"));
    if (!QFile::copy(filePath, zipPath)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("无法复制 XLSX 到临时文件");
        }
        return false;
    }

    QProcess process;
    process.setProgram(QStringLiteral("powershell"));
    process.setArguments({
        QStringLiteral("-NoProfile"),
        QStringLiteral("-ExecutionPolicy"),
        QStringLiteral("Bypass"),
        QStringLiteral("-Command"),
        QStringLiteral("Expand-Archive -LiteralPath %1 -DestinationPath %2 -Force")
            .arg(powerShellQuote(zipPath), powerShellQuote(destinationPath))
    });
    process.start();
    if (!process.waitForFinished(60000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (errorMessage) {
            *errorMessage = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
            if (errorMessage->isEmpty()) {
                *errorMessage = QStringLiteral("解压 XLSX 失败");
            }
        }
        return false;
    }

    return true;
}

QVector<QString> XlsxReader::readSharedStrings(const QString &rootPath, QString *errorMessage)
{
    QFile file(QDir(rootPath).filePath(QStringLiteral("xl/sharedStrings.xml")));
    if (!file.exists()) {
        return {};
    }
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorMessage) {
            *errorMessage = file.errorString();
        }
        return {};
    }

    QVector<QString> strings;
    QXmlStreamReader xml(&file);
    QString current;
    bool insideSi = false;

    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            if (xml.name() == QStringLiteral("si")) {
                insideSi = true;
                current.clear();
            } else if (insideSi && xml.name() == QStringLiteral("t")) {
                current.append(xml.readElementText());
            }
        } else if (xml.isEndElement() && xml.name() == QStringLiteral("si")) {
            strings.append(current);
            insideSi = false;
        }
    }

    if (xml.hasError() && errorMessage) {
        *errorMessage = xml.errorString();
    }

    return strings;
}

QVector<XlsxReader::SheetInfo> XlsxReader::readSheets(const QString &rootPath, QString *errorMessage)
{
    const QHash<QString, QString> relationships = readWorkbookRelationships(rootPath, errorMessage);
    QFile file(QDir(rootPath).filePath(QStringLiteral("xl/workbook.xml")));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorMessage) {
            *errorMessage = file.errorString();
        }
        return {};
    }

    QVector<SheetInfo> sheets;
    QXmlStreamReader xml(&file);
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement() || xml.name() != QStringLiteral("sheet")) {
            continue;
        }

        SheetInfo sheet;
        sheet.name = xml.attributes().value(QStringLiteral("name")).toString();
        sheet.relationshipId = xml.attributes().value(QStringLiteral("r:id")).toString();
        sheet.path = relationships.value(sheet.relationshipId);
        if (!sheet.name.isEmpty() && !sheet.path.isEmpty()) {
            sheets.append(sheet);
        }
    }

    return sheets;
}

QHash<QString, QString> XlsxReader::readWorkbookRelationships(const QString &rootPath, QString *errorMessage)
{
    QFile file(QDir(rootPath).filePath(QStringLiteral("xl/_rels/workbook.xml.rels")));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorMessage) {
            *errorMessage = file.errorString();
        }
        return {};
    }

    QHash<QString, QString> relationships;
    QXmlStreamReader xml(&file);
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement() || xml.name() != QStringLiteral("Relationship")) {
            continue;
        }

        const QString id = xml.attributes().value(QStringLiteral("Id")).toString();
        QString target = xml.attributes().value(QStringLiteral("Target")).toString();
        if (target.startsWith(QLatin1Char('/'))) {
            target.remove(0, 1);
            if (target.startsWith(QStringLiteral("xl/"))) {
                target.remove(0, 3);
            }
        }
        relationships.insert(id, target);
    }

    return relationships;
}

QVector<SpreadsheetRow> XlsxReader::readSheetRows(const QString &sheetPath, const QString &sheetName, const QVector<QString> &sharedStrings, QString *errorMessage)
{
    QFile file(sheetPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorMessage) {
            *errorMessage = file.errorString();
        }
        return {};
    }

    QVector<SpreadsheetRow> rows;
    SpreadsheetRow currentRow;
    QString currentCellRef;
    QString currentCellType;
    bool insideValue = false;
    QString value;

    QXmlStreamReader xml(&file);
    while (!xml.atEnd()) {
        xml.readNext();

        if (xml.isStartElement()) {
            if (xml.name() == QStringLiteral("row")) {
                currentRow = {};
                currentRow.sheetName = sheetName;
                currentRow.rowNumber = xml.attributes().value(QStringLiteral("r")).toInt();
            } else if (xml.name() == QStringLiteral("c")) {
                currentCellRef = xml.attributes().value(QStringLiteral("r")).toString();
                currentCellType = xml.attributes().value(QStringLiteral("t")).toString();
                value.clear();
            } else if (xml.name() == QStringLiteral("v") || xml.name() == QStringLiteral("t")) {
                insideValue = true;
                value.clear();
            }
        } else if (xml.isCharacters() && insideValue) {
            value.append(xml.text());
        } else if (xml.isEndElement()) {
            if (xml.name() == QStringLiteral("v") || xml.name() == QStringLiteral("t")) {
                insideValue = false;
            } else if (xml.name() == QStringLiteral("c")) {
                QString cellText = value;
                if (currentCellType == QStringLiteral("s")) {
                    const int index = value.toInt();
                    if (index >= 0 && index < sharedStrings.size()) {
                        cellText = sharedStrings.at(index);
                    }
                }

                const int column = columnIndexFromCellRef(currentCellRef);
                while (currentRow.cells.size() < column) {
                    currentRow.cells.append(QString());
                }
                if (column > 0) {
                    currentRow.cells[column - 1] = cellText;
                }
            } else if (xml.name() == QStringLiteral("row")) {
                if (!currentRow.cells.join(QString()).trimmed().isEmpty()) {
                    rows.append(currentRow);
                }
            }
        }
    }

    return rows;
}

int XlsxReader::columnIndexFromCellRef(const QString &cellRef)
{
    int column = 0;
    for (const QChar ch : cellRef) {
        if (!ch.isLetter()) {
            break;
        }
        column = column * 26 + (ch.toUpper().unicode() - 'A' + 1);
    }
    return column;
}
