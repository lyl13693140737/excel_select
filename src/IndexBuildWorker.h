#pragma once

#include "CatalogScanner.h"

#include <QObject>
#include <QString>
#include <QStringList>

class IndexBuildWorker : public QObject
{
    Q_OBJECT

public:
    IndexBuildWorker(const QString &databasePath, const QStringList &directories, bool clearFirst = false, QObject *parent = nullptr);

public slots:
    void run();

signals:
    void progressChanged(int current, int total, const QString &filePath);
    void finished(bool ok, const ScanSummary &summary, const QString &errorMessage);

private:
    QString m_databasePath;
    QStringList m_directories;
    bool m_clearFirst = false;
};
