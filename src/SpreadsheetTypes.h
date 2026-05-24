#pragma once

#include <QString>
#include <QStringList>

struct SpreadsheetRow
{
    QString sheetName;
    int rowNumber = 0;
    QStringList cells;
};
