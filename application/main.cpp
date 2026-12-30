#include "application.h"

#include <cstdio>
#include <cstring>

#include <QSettings>

#include "agentbridge.h"
#include "ai/agentapps.h"

int main(int argc, char *argv[])
{
    QSettings::setDefaultFormat(QSettings::IniFormat);

    QCoreApplication::setApplicationName(QStringLiteral("qFlipperAgent"));
    QCoreApplication::setApplicationVersion(APP_VERSION);
    QCoreApplication::setOrganizationName(QStringLiteral("Flipper Devices Inc"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("flipperdevices.com"));

    if(argc > 1 && !std::strcmp(argv[1], "mcp")) {
        return AgentBridge::run(argc, argv);
    } else if(argc > 1 && !std::strcmp(argv[1], "--disconnect-agents")) {
        QCoreApplication app(argc, argv);
        AgentApps().disconnectAll();
        return 0;
    } else if(argc > 1 && !std::strcmp(argv[1], "--connect-agent")) {
        // For the install scripts. Without a name it lists what is there.
        QCoreApplication app(argc, argv);
        AgentApps apps;
        const auto isConnected = argc > 2 && apps.connectNow(QString::fromLocal8Bit(argv[2]));
        std::fprintf(stdout, "%s\n", qPrintable(argc > 2 ? apps.status() : apps.ids().join('\n')));
        return argc > 2 && !isConnected;
    }

#if QT_VERSION < 0x060000
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif

    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::RoundPreferFloor);

    Application app(argc, argv);
    return app.exec();
}
