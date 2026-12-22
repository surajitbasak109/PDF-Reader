#include "main_window.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("pdf-reader"));
    QCoreApplication::setOrganizationName(QStringLiteral("pdf-reader"));

    MainWindow window;
    window.show();
    return application.exec();
}
