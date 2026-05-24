#include <QtTest/QtTest>

#include "OemNormalizer.h"

class TestOemNormalizer : public QObject
{
    Q_OBJECT

private slots:
    void stripsCommonSeparatorsAndUppercases()
    {
        QCOMPARE(OemNormalizer::normalize("a11-350.111 / x"), QString("A11350111X"));
        QCOMPARE(OemNormalizer::normalize("VWF 0601"), QString("VWF0601"));
        QCOMPARE(OemNormalizer::normalize("1J0_927_803"), QString("1J0927803"));
    }

    void ignoresEmptySeparatorOnlyInput()
    {
        QVERIFY(OemNormalizer::normalize(" - ./ _ ").isEmpty());
    }
};

QTEST_MAIN(TestOemNormalizer)
#include "TestOemNormalizer.moc"
