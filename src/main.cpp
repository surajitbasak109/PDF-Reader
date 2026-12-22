#include "main_window.h"

#include <QApplication>
#include <QFileInfo>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("pdf-reader"));
    QCoreApplication::setOrganizationName(QStringLiteral("pdf-reader"));

    MainWindow window;
    window.show();
    const QStringList files = application.arguments().mid(1);
    for (const QString &file : files)
        window.openDocument(QFileInfo(file).absoluteFilePath());
    return application.exec();
}
