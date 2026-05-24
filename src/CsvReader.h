#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

class CsvReader
{
public:
    static QVector<QStringList> parseText(const QString &text);
    static QVector<QStringList> parseFile(const QString &filePath, QString *errorMessage = nullptr);
};
