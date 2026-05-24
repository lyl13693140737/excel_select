#include <QtTest/QtTest>

#include "IndexBuildWorker.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTextStream>
#include <QThread>

class TestIndexBuildWorker : public QObject
{
    Q_OBJECT

private slots:
    void scansOnWorkerConnectionAndCanRunAgain()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        const QString dbPath = QDir(tempDir.path()).filePath(QStringLiteral("index.sqlite"));
        const QString csvPath = QDir(tempDir.path()).filePath(QStringLiteral("catalog.csv"));
        QVERIFY(writeFile(csvPath, "OEM,Remark\nA11-350111,first\n"));

        IndexDatabase uiDatabase;
        QVERIFY2(uiDatabase.open(dbPath), qPrintable(uiDatabase.lastError()));

        ScanSummary firstSummary;
        QVERIFY2(runWorkerScan(dbPath, {tempDir.path()}, &firstSummary), "first scan failed");
        QCOMPARE(firstSummary.discoveredFiles, 1);
        QCOMPARE(firstSummary.indexedFiles, 1);
        QCOMPARE(uiDatabase.search(QStringLiteral("A11350111"), SearchMode::Contains).size(), 1);

        QVERIFY(writeFile(csvPath, "OEM,Remark\nA11-350111,changed\nVWF 0601,new\n"));
        QVERIFY(uiDatabase.saveIndexedDirectories({tempDir.path()}));

        ScanSummary rebuildSummary;
        QVERIFY2(runWorkerScan(dbPath, {tempDir.path()}, &rebuildSummary, true), "rebuild scan failed");
        QCOMPARE(rebuildSummary.discoveredFiles, 1);
        QCOMPARE(rebuildSummary.indexedFiles, 1);
        QCOMPARE(rebuildSummary.skippedFiles, 0);
        QCOMPARE(uiDatabase.search(QStringLiteral("VWF0601"), SearchMode::Contains).size(), 1);
        QCOMPARE(uiDatabase.indexedDirectories(), QStringList{tempDir.path()});

        ScanSummary secondSummary;
        QVERIFY2(runWorkerScan(dbPath, {tempDir.path()}, &secondSummary), "second scan failed");
        QCOMPARE(secondSummary.discoveredFiles, 1);
        QCOMPARE(secondSummary.indexedFiles, 0);
        QCOMPARE(secondSummary.skippedFiles, 1);
        QCOMPARE(uiDatabase.search(QStringLiteral("A11350111"), SearchMode::Contains).size(), 1);
    }

private:
    static bool runWorkerScan(const QString &dbPath, const QStringList &directories, ScanSummary *summary, bool clearFirst = false)
    {
        QThread thread;
        IndexBuildWorker worker(dbPath, directories, clearFirst);
        worker.moveToThread(&thread);

        QSignalSpy finishedSpy(&worker, &IndexBuildWorker::finished);
        QObject::connect(&thread, &QThread::started, &worker, &IndexBuildWorker::run);
        QObject::connect(&worker, &IndexBuildWorker::finished, &thread, &QThread::quit);

        thread.start();
        const bool finished = finishedSpy.wait(10000);
        thread.quit();
        thread.wait();

        if (!finished || finishedSpy.isEmpty()) {
            return false;
        }

        const QList<QVariant> arguments = finishedSpy.takeFirst();
        if (summary) {
            *summary = arguments.at(1).value<ScanSummary>();
        }
        return arguments.at(0).toBool();
    }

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

QTEST_MAIN(TestIndexBuildWorker)
#include "TestIndexBuildWorker.moc"
