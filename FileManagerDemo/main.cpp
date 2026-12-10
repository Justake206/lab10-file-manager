#include <QApplication>
#include <QCoreApplication>
#include "mainwindow.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    // Имя организации и приложения до создания окна — от них зависит
    // QStandardPaths::AppDataLocation.
    QCoreApplication::setOrganizationName(QStringLiteral("Justake206"));
    QCoreApplication::setApplicationName(QStringLiteral("FileManagerDemo"));

    MainWindow window;
    window.show();
    return app.exec();
}