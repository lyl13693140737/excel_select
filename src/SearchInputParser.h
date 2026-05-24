#pragma once

#include <QString>
#include <QStringList>

class SearchInputParser
{
public:
    static QStringList parseClipboardText(const QString &text);
};
