#include <QtTest/QtTest>

#include "IndexDatabase.h"

class TestIndexDatabase : public QObject
{
    Q_OBJECT

private slots:
    void persistsDirectoriesAndCountsIndexedFiles()
    {
        IndexDatabase db;
        QVERIFY(db.openInMemory());
        QVERIFY(db.recreateSchema());

        const QStringList dirs{
            QStringLiteral("C:/catalogs/main"),
            QStringLiteral("D:/catalogs/extra")
        };
        QVERIFY(db.saveIndexedDirectories(dirs));
        QCOMPARE(db.indexedDirectories(), dirs);
        QCOMPARE(db.indexedFileCount(), 0);

        QVERIFY(db.upsertFile("C:/catalogs/main/KEFENG.xlsx", "KEFENG.xlsx", 123, 456) > 0);
        QVERIFY(db.upsertFile("D:/catalogs/extra/other.csv", "other.csv", 321, 654) > 0);
        QCOMPARE(db.indexedFileCount(), 2);

        QVERIFY(db.clear());
        QCOMPARE(db.indexedFileCount(), 0);
        QCOMPARE(db.indexedDirectories(), dirs);
    }

    void findsNormalizedMatchesAndKeepsSourceContext()
    {
        IndexDatabase db;
        QVERIFY(db.openInMemory());
        QVERIFY(db.recreateSchema());

        const qint64 fileId = db.upsertFile("C:/catalogs/KEFENG.xlsx", "KEFENG.xlsx", 123, 456);
        QVERIFY(fileId > 0);

        IndexRow row;
        row.fileId = fileId;
        row.sheetName = "Sheet1";
        row.rowNumber = 2;
        row.rowText = "ABS SENSOR | 08001HB001 | 1J0927803 1H0927807 A11-350111";
        row.tokens = {
            CellToken{3, "1J0927803 1H0927807 A11-350111"}
        };

        QVERIFY(db.addRow(row));

        const auto results = db.search("A11350111", SearchMode::Contains);
        QCOMPARE(results.size(), 1);
        QCOMPARE(results.first().fileName, QString("KEFENG.xlsx"));
        QCOMPARE(results.first().sheetName, QString("Sheet1"));
        QCOMPARE(results.first().rowNumber, 2);
        QCOMPARE(results.first().cellText, QString("1J0927803 1H0927807 A11-350111"));
    }
};

QTEST_MAIN(TestIndexDatabase)
#include "TestIndexDatabase.moc"
