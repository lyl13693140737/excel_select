#include <QtTest/QtTest>

#include "SearchInputParser.h"

class TestSearchInputParser : public QObject
{
    Q_OBJECT

private slots:
    void splitsExcelClipboardRowsAndColumnsWithoutSplittingSpacesInsideValues()
    {
        const QString text = "A11-350111\tVWF 0601\r\n\t1J0927803\t\nA11-350111";
        const QStringList values = SearchInputParser::parseClipboardText(text);

        QCOMPARE(values, QStringList({
                     QStringLiteral("A11-350111"),
                     QStringLiteral("VWF 0601"),
                     QStringLiteral("1J0927803")
                 }));
    }
};

QTEST_MAIN(TestSearchInputParser)
#include "TestSearchInputParser.moc"
