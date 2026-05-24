#pragma once

#include "IndexDatabase.h"

#include <QMainWindow>
#include <QPair>

class QLineEdit;
class QListWidget;
class QPushButton;
class QTableWidget;
class QLabel;
class QProgressBar;
class QThread;

QMainWindow *createMainWindow();

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    explicit MainWindow(const QString &databasePath, QWidget *parent = nullptr);
    ~MainWindow() override { stopIndexThread(); }

private slots:
    void addDirectory();
    void removeSelectedDirectory();
    void rebuildIndex();
    void rebuildIndexFromScratch();
    void addClipboardNumbers();
    void removeSelectedSearchNumber();
    void clearSearchNumbers();
    void runSearch();
    void openSelectedResult(int row, int column);

private:
    friend class TestMainWindowSearch;

    void setupUi();
    void setupDatabase(const QString &databasePath = QString());
    QStringList directories() const;
    QStringList searchNumbers() const;
    bool containsSearchNumber(const QString &number) const;
    void setBusy(bool busy);
    void stopIndexThread();
    void saveDirectories();
    void loadDirectories();
    void updateIndexFileCount();
    void startIndexBuild(bool clearFirst);
    void populateResults(const QVector<QPair<QString, SearchResult>> &results);

    IndexDatabase m_database;
    QListWidget *m_directoryList = nullptr;
    QPushButton *m_addDirectoryButton = nullptr;
    QPushButton *m_removeDirectoryButton = nullptr;
    QPushButton *m_scanButton = nullptr;
    QPushButton *m_rebuildAllButton = nullptr;
    QListWidget *m_searchNumberList = nullptr;
    QPushButton *m_addNumberButton = nullptr;
    QPushButton *m_removeNumberButton = nullptr;
    QPushButton *m_clearNumbersButton = nullptr;
    QPushButton *m_searchButton = nullptr;
    QTableWidget *m_resultsTable = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_indexCountLabel = nullptr;
    QProgressBar *m_progressBar = nullptr;
    QThread *m_indexThread = nullptr;
};
