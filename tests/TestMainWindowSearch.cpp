#include <QtTest/QtTest>

#include "MainWindow.h"

#include <QLabel>
#include <QListWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QDir>

class TestMainWindowSearch : public QObject
{
    Q_OBJECT

private slots:
    void loadsSavedDirectoriesAndShowsIndexedFileCount()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        const QString dbPath = QDir(tempDir.path()).filePath(QStringLiteral("index.sqlite"));
        const QString catalogDir = QDir(tempDir.path()).filePath(QStringLiteral("catalogs"));

        {
            IndexDatabase db;
            QVERIFY2(db.open(dbPath), qPrintable(db.lastError()));
            QVERIFY(db.saveIndexedDirectories({catalogDir}));
            QVERIFY(db.upsertFile(QDir(catalogDir).filePath(QStringLiteral("test.csv")), QStringLiteral("test.csv"), 10, 20) > 0);
        }

        MainWindow window(dbPath);

        QCOMPARE(window.m_directoryList->count(), 1);
        QCOMPARE(window.m_directoryList->item(0)->text(), catalogDir);
        QCOMPARE(window.m_indexCountLabel->text(), QStringLiteral("索引文件：1 个"));
    }

    void searchesMultipleNumbersWithoutCrashing()
    {
        MainWindow window(QStringLiteral(":memory:"));

        const qint64 fileId = window.m_database.upsertFile("C:/catalogs/test.csv", "test.csv", 10, 20);
        QVERIFY(fileId > 0);

        IndexRow row;
        row.fileId = fileId;
        row.sheetName = "CSV";
        row.rowNumber = 2;
        row.rowText = "A11-350111 | VWF 0601 | 1J0927803";
        row.tokens = {
            CellToken{1, "A11-350111"},
            CellToken{2, "VWF 0601"},
            CellToken{3, "1J0927803"}
        };
        QVERIFY(window.m_database.addRow(row));

        window.m_searchNumberList->addItems({
            QStringLiteral("A11350111"),
            QStringLiteral("VWF0601"),
            QStringLiteral("1J0927803")
        });

        window.runSearch();

        QCOMPARE(window.m_resultsTable->rowCount(), 3);
        QCOMPARE(window.m_resultsTable->item(0, 0)->text(), QStringLiteral("A11350111"));
        QVERIFY(window.m_resultsTable->item(0, 5));
    }

};

QTEST_MAIN(TestMainWindowSearch)
#include "TestMainWindowSearch.moc"
