#include "IndexBuildWorker.h"

#include "IndexDatabase.h"

#include <QMetaType>

IndexBuildWorker::IndexBuildWorker(const QString &databasePath, const QStringList &directories, bool clearFirst, QObject *parent)
    : QObject(parent)
    , m_databasePath(databasePath)
    , m_directories(directories)
    , m_clearFirst(clearFirst)
{
    qRegisterMetaType<ScanSummary>("ScanSummary");
}

void IndexBuildWorker::run()
{
    IndexDatabase database;
    if (!database.open(m_databasePath)) {
        emit finished(false, {}, database.lastError());
        return;
    }

    if (m_clearFirst && !database.clear()) {
        emit finished(false, {}, database.lastError());
        return;
    }

    CatalogScanner scanner(&database);
    connect(&scanner, &CatalogScanner::progressChanged, this, &IndexBuildWorker::progressChanged);

    QString errorMessage;
    const bool ok = scanner.scanDirectories(m_directories, &errorMessage);
    emit finished(ok, scanner.lastSummary(), errorMessage);
}
