#include "MainWindow.h"

#include <QApplication>
#include <QIcon>
#include <QMainWindow>
#include <memory>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("小黑不黑_OEM检索工具"));
    QApplication::setApplicationDisplayName(QStringLiteral("小黑不黑_OEM检索工具"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/logo.png")));

    std::unique_ptr<QMainWindow> window(createMainWindow());
    window->show();

    return app.exec();
}
