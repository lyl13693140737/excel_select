#include <QtTest/QtTest>

#include "CatalogScanner.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>

class TestCatalogScanner : public QObject
{
    Q_OBJECT

private slots:
    void discoversSpreadsheetFilesRecursively()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QDir root(tempDir.path());
        QVERIFY(root.mkpath(QStringLiteral("nested/catalogs")));

        const QString rootCsvPath = root.filePath(QStringLiteral("root.csv"));
        const QString nestedCsvPath = root.filePath(QStringLiteral("nested/catalogs/KEFENG.csv"));
        QVERIFY(writeFile(rootCsvPath, "OEM,Remark\nA11-350111,root\n"));
        QVERIFY(writeFile(nestedCsvPath, "OEM,Remark\nVWF 0601,nested\n"));

        IndexDatabase db;
        QVERIFY(db.openInMemory());
        QVERIFY(db.recreateSchema());

        CatalogScanner scanner(&db);
        QString error;
        QVERIFY2(scanner.scanDirectories({tempDir.path()}, &error), qPrintable(error));
        QCOMPARE(scanner.lastSummary().discoveredFiles, 2);
        QCOMPARE(scanner.lastSummary().indexedFiles, 2);
        QCOMPARE(db.search("A11350111", SearchMode::Contains).size(), 1);
        QCOMPARE(db.search("VWF0601", SearchMode::Contains).size(), 1);
    }

    void skipsUnchangedFilesAndRemovesDeletedFiles()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        const QString csvPath = tempDir.path() + "/KEFENG.csv";
        QVERIFY(writeFile(csvPath, "OEM,Remark\nA11-350111,first\n"));

        IndexDatabase db;
        QVERIFY(db.openInMemory());
        QVERIFY(db.recreateSchema());

        CatalogScanner scanner(&db);
        QString error;
        QVERIFY2(scanner.scanDirectories({tempDir.path()}, &error), qPrintable(error));
        QCOMPARE(scanner.lastSummary().discoveredFiles, 1);
        QCOMPARE(scanner.lastSummary().indexedFiles, 1);
        QCOMPARE(scanner.lastSummary().skippedFiles, 0);

        QCOMPARE(db.search("A11350111", SearchMode::Contains).size(), 1);

        QVERIFY2(scanner.scanDirectories({tempDir.path()}, &error), qPrintable(error));
        QCOMPARE(scanner.lastSummary().discoveredFiles, 1);
        QCOMPARE(scanner.lastSummary().indexedFiles, 0);
        QCOMPARE(scanner.lastSummary().skippedFiles, 1);
        QCOMPARE(db.search("A11350111", SearchMode::Contains).size(), 1);

        QVERIFY(QFile::remove(csvPath));
        QVERIFY2(scanner.scanDirectories({tempDir.path()}, &error), qPrintable(error));
        QCOMPARE(scanner.lastSummary().discoveredFiles, 0);
        QCOMPARE(scanner.lastSummary().deletedFiles, 1);
        QCOMPARE(db.search("A11350111", SearchMode::Contains).size(), 0);
    }

    void skipsOfficeTempAndContinuesAfterUnreadableSpreadsheets()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        const QString csvPath = tempDir.path() + "/valid.csv";
        const QString lockPath = tempDir.path() + "/~$open.xlsx";
        const QString badPath = tempDir.path() + "/broken.xlsx";
        QVERIFY(writeFile(csvPath, "OEM,Remark\nA11-350111,first\n"));
        QVERIFY(writeFile(lockPath, "not a workbook\n"));
        QVERIFY(writeFile(badPath, "not a workbook\n"));

        IndexDatabase db;
        QVERIFY(db.openInMemory());
        QVERIFY(db.recreateSchema());

        CatalogScanner scanner(&db);
        QString warnings;
        QVERIFY2(scanner.scanDirectories({tempDir.path()}, &warnings), qPrintable(warnings));
        QCOMPARE(scanner.lastSummary().discoveredFiles, 2);
        QCOMPARE(scanner.lastSummary().indexedFiles, 1);
        QCOMPARE(scanner.lastSummary().failedFiles, 1);
        QVERIFY2(warnings.contains(QStringLiteral("broken.xlsx")), qPrintable(warnings));
        QVERIFY(!warnings.contains(QStringLiteral("~$open.xlsx")));
        QCOMPARE(db.search("A11350111", SearchMode::Contains).size(), 1);
    }

private:
    static bool writeFile(const QString &path, const QString &content)
    {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            return false;
        }
        QTextStream stream(&file);
        stream << content;
        return true;
    }
};

QTEST_MAIN(TestCatalogScanner)
#include "TestCatalogScanner.moc"
