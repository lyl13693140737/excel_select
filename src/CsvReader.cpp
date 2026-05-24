#include "CsvReader.h"

#include <QFile>
#include <QTextStream>

QVector<QStringList> CsvReader::parseText(const QString &text)
{
    QVector<QStringList> rows;
    QStringList row;
    QString cell;
    bool inQuotes = false;

    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);

        if (inQuotes) {
            if (ch == '"') {
                if (i + 1 < text.size() && text.at(i + 1) == '"') {
                    cell.append('"');
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                cell.append(ch);
            }
            continue;
        }

        if (ch == '"') {
            inQuotes = true;
        } else if (ch == ',') {
            row.append(cell);
            cell.clear();
        } else if (ch == '\n') {
            row.append(cell);
            rows.append(row);
            row.clear();
            cell.clear();
        } else if (ch != '\r') {
            cell.append(ch);
        }
    }

    if (!cell.isEmpty() || !row.isEmpty()) {
        row.append(cell);
        rows.append(row);
    }

    return rows;
}

QVector<QStringList> CsvReader::parseFile(const QString &filePath, QString *errorMessage)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorMessage) {
            *errorMessage = file.errorString();
        }
        return {};
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    return parseText(stream.readAll());
}
