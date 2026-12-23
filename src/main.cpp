#include "main_window.h"

#include <QApplication>
#include <QDebug>
#include <QFileInfo>
#include <QFile>
#include <QStandardPaths>
#include <QTimer>
#include <QMessageLogContext>
#include <cstdio>
#include <exception>

namespace {
QFile logFile;
}

void writeStartupDiagnostic(const char *message)
{
    const QByteArray line = QByteArray("[ui] ") + message + "\n";
    std::fprintf(stderr, "%s", line.constData());
    std::fflush(stderr);
    if (logFile.isOpen()) {
        logFile.write(line);
        logFile.flush();
    }
}

namespace {
void terminalMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const QByteArray line = qFormatLogMessage(type, context, message).toLocal8Bit();
    std::fprintf(stderr, "%s\n", line.constData());
    std::fflush(stderr);
    if (logFile.isOpen()) {
        logFile.write(line);
        logFile.write("\n");
        logFile.flush();
    }
}
}

int main(int argc, char *argv[])
{
    qInstallMessageHandler(terminalMessageHandler);
    logFile.setFileName(QStandardPaths::writableLocation(QStandardPaths::TempLocation)
                        + QStringLiteral("/paperpicked-pdf-debug.log"));
    logFile.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text);
    std::fprintf(stderr, "[startup] Paperpicked PDF starting\n");
    std::fflush(stderr);
    if (logFile.isOpen()) {
        logFile.write("[startup] Paperpicked PDF starting\n");
        logFile.flush();
    }
    QApplication application(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("pdf-reader"));
    QCoreApplication::setOrganizationName(QStringLiteral("pdf-reader"));

    try {
        MainWindow window;
        window.show();
        std::fprintf(stderr, "[startup] Main window shown, entering event loop\n");
        std::fflush(stderr);
        if (logFile.isOpen()) {
            logFile.write("[startup] Main window shown, entering event loop\n");
            logFile.flush();
        }
        QTimer::singleShot(1000, &window, [&window]() {
            const QByteArray state = QStringLiteral("[ui] visible=%1 minimized=%2 geometry=%3,%4 %5x%6 active=%7 title='%8'\n")
                .arg(window.isVisible()).arg(window.isMinimized())
                .arg(window.frameGeometry().x()).arg(window.frameGeometry().y())
                .arg(window.frameGeometry().width()).arg(window.frameGeometry().height())
                .arg(window.isActiveWindow()).arg(window.windowTitle()).toLocal8Bit();
            std::fprintf(stderr, "%s", state.constData());
            std::fflush(stderr);
            if (logFile.isOpen()) { logFile.write(state); logFile.flush(); }
        });
        const QStringList files = application.arguments().mid(1);
        for (const QString &file : files) {
            std::fprintf(stderr, "[startup] Opening argument: %s\n", QFileInfo(file).absoluteFilePath().toLocal8Bit().constData());
            window.openDocument(QFileInfo(file).absoluteFilePath());
        }
        const int result = application.exec();
        std::fprintf(stderr, "[exit] Qt event loop returned %d\n", result);
        std::fflush(stderr);
        if (logFile.isOpen()) {
            logFile.write(QByteArray("[exit] Qt event loop returned ") + QByteArray::number(result) + "\n");
            logFile.flush();
        }
        return result;
    } catch (const std::exception &error) {
        std::fprintf(stderr, "[fatal] Unhandled C++ exception: %s\n", error.what());
    } catch (...) {
        std::fprintf(stderr, "[fatal] Unknown unhandled C++ exception\n");
    }
    std::fflush(stderr);
    return 1;
}
