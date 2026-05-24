#include "MainWindow.h"

#include "IndexBuildWorker.h"
#include "OemNormalizer.h"
#include "SearchInputParser.h"

#include <QApplication>
#include <QBrush>
#include <QClipboard>
#include <QColor>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTableWidget>
#include <QThread>
#include <QUrl>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setupUi();
    setupDatabase();
}

MainWindow::MainWindow(const QString &databasePath, QWidget *parent)
    : QMainWindow(parent)
{
    setupUi();
    setupDatabase(databasePath);
}

QMainWindow *createMainWindow()
{
    return new MainWindow();
}

void MainWindow::stopIndexThread()
{
    if (m_indexThread && m_indexThread->isRunning()) {
        m_indexThread->quit();
        m_indexThread->wait();
    }
}

void MainWindow::setupUi()
{
    auto *central = new QWidget(this);
    auto *rootLayout = new QHBoxLayout(central);

    auto *leftPanel = new QWidget(central);
    auto *leftLayout = new QVBoxLayout(leftPanel);
    auto *directoryTitle = new QLabel(QStringLiteral("目录"), leftPanel);
    m_directoryList = new QListWidget(leftPanel);
    m_addDirectoryButton = new QPushButton(QStringLiteral("添加目录"), leftPanel);
    m_removeDirectoryButton = new QPushButton(QStringLiteral("移除目录"), leftPanel);
    m_scanButton = new QPushButton(QStringLiteral("扫描/更新索引"), leftPanel);
    m_rebuildAllButton = new QPushButton(QStringLiteral("清除并重建索引"), leftPanel);
    m_progressBar = new QProgressBar(leftPanel);
    m_progressBar->setRange(0, 1);
    m_progressBar->setValue(0);

    leftLayout->addWidget(directoryTitle);
    leftLayout->addWidget(m_directoryList, 1);
    leftLayout->addWidget(m_addDirectoryButton);
    leftLayout->addWidget(m_removeDirectoryButton);
    leftLayout->addWidget(m_scanButton);
    leftLayout->addWidget(m_rebuildAllButton);
    leftLayout->addWidget(m_progressBar);
    leftPanel->setMinimumWidth(260);

    auto *rightPanel = new QWidget(central);
    auto *rightLayout = new QVBoxLayout(rightPanel);

    auto *searchGroup = new QGroupBox(QStringLiteral("待检索 OEM 号码"), rightPanel);
    auto *searchGroupLayout = new QVBoxLayout(searchGroup);
    m_searchNumberList = new QListWidget(searchGroup);
    m_searchNumberList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_searchNumberList->setMinimumHeight(120);

    auto *searchButtonLayout = new QHBoxLayout();
    m_addNumberButton = new QPushButton(QStringLiteral("添加号码"), searchGroup);
    m_removeNumberButton = new QPushButton(QStringLiteral("移除选中"), searchGroup);
    m_clearNumbersButton = new QPushButton(QStringLiteral("清空列表"), searchGroup);
    m_searchButton = new QPushButton(QStringLiteral("检索"), searchGroup);
    searchButtonLayout->addWidget(m_addNumberButton);
    searchButtonLayout->addWidget(m_removeNumberButton);
    searchButtonLayout->addWidget(m_clearNumbersButton);
    searchButtonLayout->addStretch(1);
    searchButtonLayout->addWidget(m_searchButton);

    searchGroupLayout->addWidget(m_searchNumberList);
    searchGroupLayout->addLayout(searchButtonLayout);

    m_resultsTable = new QTableWidget(rightPanel);
    m_resultsTable->setColumnCount(8);
    m_resultsTable->setHorizontalHeaderLabels({
        QStringLiteral("搜索号码"),
        QStringLiteral("文件"),
        QStringLiteral("Sheet"),
        QStringLiteral("行"),
        QStringLiteral("列"),
        QStringLiteral("匹配内容"),
        QStringLiteral("整行预览"),
        QStringLiteral("分数")
    });
    m_resultsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_resultsTable->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Stretch);
    m_resultsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_resultsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_resultsTable->setAlternatingRowColors(true);

    m_statusLabel = new QLabel(QStringLiteral("请选择目录并建立索引"), rightPanel);
    m_indexCountLabel = new QLabel(this);
    statusBar()->addPermanentWidget(m_indexCountLabel);

    rightLayout->addWidget(searchGroup);
    rightLayout->addWidget(m_resultsTable, 1);
    rightLayout->addWidget(m_statusLabel);

    rootLayout->addWidget(leftPanel);
    rootLayout->addWidget(rightPanel, 1);

    setCentralWidget(central);
    resize(1220, 760);
    setWindowTitle(QStringLiteral("小黑不黑_OEM检索工具"));

    connect(m_addDirectoryButton, &QPushButton::clicked, this, &MainWindow::addDirectory);
    connect(m_removeDirectoryButton, &QPushButton::clicked, this, &MainWindow::removeSelectedDirectory);
    connect(m_scanButton, &QPushButton::clicked, this, &MainWindow::rebuildIndex);
    connect(m_rebuildAllButton, &QPushButton::clicked, this, &MainWindow::rebuildIndexFromScratch);
    connect(m_addNumberButton, &QPushButton::clicked, this, &MainWindow::addClipboardNumbers);
    connect(m_removeNumberButton, &QPushButton::clicked, this, &MainWindow::removeSelectedSearchNumber);
    connect(m_clearNumbersButton, &QPushButton::clicked, this, &MainWindow::clearSearchNumbers);
    connect(m_searchButton, &QPushButton::clicked, this, &MainWindow::runSearch);
    connect(m_resultsTable, &QTableWidget::cellDoubleClicked, this, &MainWindow::openSelectedResult);
}

void MainWindow::setupDatabase(const QString &databasePath)
{
    if (databasePath == QStringLiteral(":memory:")) {
        if (!m_database.openInMemory() || !m_database.recreateSchema()) {
            QMessageBox::critical(this, QStringLiteral("数据库错误"), m_database.lastError());
        }
        loadDirectories();
        updateIndexFileCount();
        return;
    }

    QString dbPath = databasePath;
    if (dbPath.isEmpty()) {
        const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dataDir);
        dbPath = QDir(dataDir).filePath(QStringLiteral("oemfinder.sqlite"));
    }

    if (!m_database.open(dbPath)) {
        QMessageBox::critical(this, QStringLiteral("数据库错误"), m_database.lastError());
        return;
    }

    loadDirectories();
    updateIndexFileCount();
}

void MainWindow::addDirectory()
{
    const QString directory = QFileDialog::getExistingDirectory(this, QStringLiteral("选择 Excel 目录"));
    if (directory.isEmpty()) {
        return;
    }

    for (int i = 0; i < m_directoryList->count(); ++i) {
        if (m_directoryList->item(i)->text() == directory) {
            return;
        }
    }

    m_directoryList->addItem(directory);
    saveDirectories();
}

void MainWindow::removeSelectedDirectory()
{
    const int row = m_directoryList->currentRow();
    if (row < 0) {
        return;
    }

    delete m_directoryList->takeItem(row);
    saveDirectories();
}

void MainWindow::rebuildIndex()
{
    startIndexBuild(false);
}

void MainWindow::rebuildIndexFromScratch()
{
    startIndexBuild(true);
}

void MainWindow::startIndexBuild(bool clearFirst)
{
    if (m_indexThread) {
        return;
    }

    const QStringList dirs = directories();
    if (dirs.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先添加至少一个目录"));
        return;
    }

    saveDirectories();
    setBusy(true);
    m_progressBar->setRange(0, 0);
    m_statusLabel->setText(clearFirst
                               ? QStringLiteral("正在清除旧索引并重新建立，请稍候...")
                               : QStringLiteral("正在建立索引，请稍候..."));

    auto *thread = new QThread(this);
    auto *worker = new IndexBuildWorker(m_database.databasePath(), dirs, clearFirst);
    worker->moveToThread(thread);

    m_indexThread = thread;

    connect(thread, &QThread::started, worker, &IndexBuildWorker::run);
    connect(worker, &IndexBuildWorker::progressChanged, this, [this](int current, int total, const QString &filePath) {
        m_progressBar->setRange(0, total);
        m_progressBar->setValue(current);
        m_statusLabel->setText(QStringLiteral("正在扫描：%1").arg(filePath));
    });
    connect(worker, &IndexBuildWorker::finished, this, [this](bool ok, const ScanSummary &summary, const QString &errorMessage) {
        setBusy(false);
        m_progressBar->setRange(0, 1);
        m_progressBar->setValue(1);

        if (!ok) {
            QMessageBox::warning(this, QStringLiteral("扫描失败"), errorMessage);
            m_statusLabel->setText(QStringLiteral("扫描失败"));
            updateIndexFileCount();
            return;
        }

        m_statusLabel->setText(QStringLiteral("索引完成：发现 %1 个文件，更新 %2 个，跳过 %3 个，失败 %4 个，删除 %5 个")
                                   .arg(summary.discoveredFiles)
                                   .arg(summary.indexedFiles)
                                   .arg(summary.skippedFiles)
                                   .arg(summary.failedFiles)
                                   .arg(summary.deletedFiles));
        updateIndexFileCount();
    });
    connect(worker, &IndexBuildWorker::finished, thread, &QThread::quit);
    connect(worker, &IndexBuildWorker::finished, worker, &QObject::deleteLater);
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    connect(thread, &QThread::finished, this, [this]() {
        m_indexThread = nullptr;
    });

    thread->start();
}

void MainWindow::addClipboardNumbers()
{
    const QString clipboardText = QApplication::clipboard()->text();
    const QStringList numbers = SearchInputParser::parseClipboardText(clipboardText);
    if (numbers.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("剪贴板里没有可添加的 OEM 号码"));
        return;
    }

    int added = 0;
    for (const QString &number : numbers) {
        if (containsSearchNumber(number)) {
            continue;
        }
        m_searchNumberList->addItem(number);
        ++added;
    }

    m_statusLabel->setText(QStringLiteral("已添加 %1 个号码，列表共有 %2 个")
                               .arg(added)
                               .arg(m_searchNumberList->count()));
}

void MainWindow::removeSelectedSearchNumber()
{
    const auto selectedItems = m_searchNumberList->selectedItems();
    for (QListWidgetItem *item : selectedItems) {
        delete m_searchNumberList->takeItem(m_searchNumberList->row(item));
    }
}

void MainWindow::clearSearchNumbers()
{
    m_searchNumberList->clear();
    m_resultsTable->setRowCount(0);
    m_statusLabel->setText(QStringLiteral("号码列表已清空"));
}

void MainWindow::runSearch()
{
    const QStringList numbers = searchNumbers();
    if (numbers.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先通过“添加号码”把剪贴板内容加入列表"));
        return;
    }

    QVector<QPair<QString, SearchResult>> allResults;
    for (const QString &number : numbers) {
        const QVector<SearchResult> results = m_database.search(number, SearchMode::Contains);
        for (const SearchResult &result : results) {
            allResults.append(qMakePair(number, result));
        }
    }

    populateResults(allResults);
    m_statusLabel->setText(QStringLiteral("已检索 %1 个号码，找到 %2 条结果")
                               .arg(numbers.size())
                               .arg(allResults.size()));
}

void MainWindow::openSelectedResult(int row, int)
{
    const QTableWidgetItem *item = m_resultsTable->item(row, 1);
    if (!item) {
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(item->data(Qt::UserRole).toString()));
}

QStringList MainWindow::directories() const
{
    QStringList dirs;
    for (int i = 0; i < m_directoryList->count(); ++i) {
        dirs.append(m_directoryList->item(i)->text());
    }
    return dirs;
}

QStringList MainWindow::searchNumbers() const
{
    QStringList numbers;
    for (int i = 0; i < m_searchNumberList->count(); ++i) {
        numbers.append(m_searchNumberList->item(i)->text());
    }
    return numbers;
}

bool MainWindow::containsSearchNumber(const QString &number) const
{
    const QString normalized = OemNormalizer::normalize(number);
    for (int i = 0; i < m_searchNumberList->count(); ++i) {
        if (OemNormalizer::normalize(m_searchNumberList->item(i)->text()) == normalized) {
            return true;
        }
    }
    return false;
}

void MainWindow::setBusy(bool busy)
{
    m_addDirectoryButton->setEnabled(!busy);
    m_removeDirectoryButton->setEnabled(!busy);
    m_scanButton->setEnabled(!busy);
    m_addNumberButton->setEnabled(!busy);
    m_removeNumberButton->setEnabled(!busy);
    m_clearNumbersButton->setEnabled(!busy);
    m_searchButton->setEnabled(!busy);
    m_rebuildAllButton->setEnabled(!busy);
}

void MainWindow::saveDirectories()
{
    if (!m_database.saveIndexedDirectories(directories())) {
        m_statusLabel->setText(QStringLiteral("目录保存失败：%1").arg(m_database.lastError()));
    }
}

void MainWindow::loadDirectories()
{
    m_directoryList->clear();
    m_directoryList->addItems(m_database.indexedDirectories());
}

void MainWindow::updateIndexFileCount()
{
    m_indexCountLabel->setText(QStringLiteral("索引文件：%1 个").arg(m_database.indexedFileCount()));
}

void MainWindow::populateResults(const QVector<QPair<QString, SearchResult>> &results)
{
    m_resultsTable->setRowCount(results.size());
    const QBrush matchBrush(QColor(190, 0, 0));

    for (int row = 0; row < results.size(); ++row) {
        const QString &queryText = results.at(row).first;
        const SearchResult &result = results.at(row).second;

        m_resultsTable->setItem(row, 0, new QTableWidgetItem(queryText));

        auto *fileItem = new QTableWidgetItem(result.fileName);
        fileItem->setData(Qt::UserRole, result.filePath);
        m_resultsTable->setItem(row, 1, fileItem);
        m_resultsTable->setItem(row, 2, new QTableWidgetItem(result.sheetName));
        m_resultsTable->setItem(row, 3, new QTableWidgetItem(QString::number(result.rowNumber)));
        m_resultsTable->setItem(row, 4, new QTableWidgetItem(QString::number(result.columnNumber)));

        auto *matchItem = new QTableWidgetItem(result.cellText);
        matchItem->setForeground(matchBrush);
        m_resultsTable->setItem(row, 5, matchItem);

        m_resultsTable->setItem(row, 6, new QTableWidgetItem(result.rowText));
        m_resultsTable->setItem(row, 7, new QTableWidgetItem(QString::number(result.score)));
    }
}
