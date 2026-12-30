// ultra-tiler-settings: the settings window, or a command-line action.
#include "cli.h"
#include "core/profile.h"
#include "settingsmodel.h"

#include <QApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTextStream>

int main(int argc, char **argv)
{
    if (argc > 1) { // a command-line action: no window, no GUI
        QCoreApplication app(argc, argv);
        QString out, err;
        const int status = Cli::run(app.arguments(), out, err, Cli::reloadEffect);
        QTextStream(stdout) << out;
        QTextStream(stderr) << err;
        if (status != Cli::OPEN_WINDOW) {
            return status;
        }
    }
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ultra-tiler-settings"));
    app.setApplicationDisplayName(QStringLiteral("ultra-tiler settings"));
    app.setDesktopFileName(QStringLiteral("org.kde.ultratiler.settings"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("preferences-system-windows")));
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("org.kde.desktop")); // the Plasma theme's controls and colors
    }
    SettingsModel model(QStringLiteral(":/ultratiler.kcfg"), Profile::defaultDir(), Cli::reloadEffect);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("settings"), &model);
    engine.load(QUrl(QStringLiteral("qrc:/main.qml")));
    return engine.rootObjects().isEmpty() ? 1 : app.exec();
}
