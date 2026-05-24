#include <QtTest/QtTest>

#include "CsvReader.h"

class TestCsvReader : public QObject
{
    Q_OBJECT

private slots:
    void parsesQuotedCommasAndEscapedQuotes()
    {
        const auto rows = CsvReader::parseText("OEM,Remark\n\"A11-350111\",\"left, inner\"\n\"VWF 0601\",\"has \"\"quote\"\"\"\n");

        QCOMPARE(rows.size(), 3);
        QCOMPARE(rows.at(1).at(0), QString("A11-350111"));
        QCOMPARE(rows.at(1).at(1), QString("left, inner"));
        QCOMPARE(rows.at(2).at(0), QString("VWF 0601"));
        QCOMPARE(rows.at(2).at(1), QString("has \"quote\""));
    }
};

QTEST_MAIN(TestCsvReader)
#include "TestCsvReader.moc"
