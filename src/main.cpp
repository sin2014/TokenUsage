#include "MainWindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QFont>

int main(int argc, char* argv[])
{
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("TokenUsageLite"));
    QCoreApplication::setApplicationName(QStringLiteral("TokenUsageLite"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.3.7"));
    QApplication::setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9));
    QApplication::setWindowIcon(MainWindow::applicationIcon());

    MainWindow window;
    window.show();
    return application.exec();
}
