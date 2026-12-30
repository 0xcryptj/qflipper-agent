#include "application.h"

#include <QDir>
#include <QDebug>
#include <QDirIterator>
#include <QTimer>
#include <QLocale>
#include <QSysInfo>
#include <QDateTime>
#include <QTranslator>
#include <QQmlEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QFontDatabase>
#include <QLoggingCategory>
#include <QCommandLineParser>
#include <QtQuickControls2/QQuickStyle>

#include "updateregistry.h"
#include "deviceregistry.h"
#include "screencanvas.h"
#include "preferences.h"
#include "backenderror.h"
#include "inputevent.h"
#include "logger.h"

Q_LOGGING_CATEGORY(LOG_APP, "APP")

// Unlike qmlRegisterSingletonInstance(), works with more than one engine, which live reload needs
template<class T>
static void registerSingleton(const char *name, T *instance)
{
    qmlRegisterSingletonType<T>("QFlipper", 1, 0, name, [instance](QQmlEngine*, QJSEngine*) -> QObject* {
        QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
        return instance;
    });
}

Application::Application(int &argc, char **argv):
    QtSingleApplication(QStringLiteral("qFlipperAgent"), argc, argv),
    // No self-update: the official channel would replace this fork with stock qFlipper
    m_updateRegistry(QString()),
    m_metrics(&m_backend),
    m_chat(&m_backend, &m_metrics),
    m_isDeveloperMode(QGuiApplication::queryKeyboardModifiers() & Qt::KeyboardModifier::AltModifier),
    m_updateStatus(UpdateStatus::NoUpdates)
{
    if(isRunning()) {
        sendMessage(QStringLiteral("IT'S ME."));
        std::exit(0);
        return;
    }

    initCommandOptions();
    initConnections();
    initLogger();

    // Not earlier: a second instance would still be here
    m_agents = std::make_unique<McpServer>(&m_chat);
    m_agentApps = std::make_unique<AgentApps>();
    m_webLink = std::make_unique<WebLink>(McpServer::port());
    m_agents->setWebLink(m_webLink.get());

    initQmlTypes();
    initTranslations();
    initStyles();
    initFonts();
    initGUI();

    qCInfo(LOG_APP).noquote() << APP_NAME << "version" << APP_VERSION << "commit"
                              << APP_COMMIT << QDateTime::fromSecsSinceEpoch(APP_TIMESTAMP).toString(Qt::ISODate);

    qCInfo(LOG_APP).noquote() << "OS info:" << QSysInfo::prettyProductName() << QSysInfo::productVersion() << QSysInfo::kernelVersion() << "Qt" << qVersion();

    if(m_isDeveloperMode) {
        qCCritical(LOG_APP) << "Developer mode is enabled! Please be careful.";
    }
}

Application::~Application()
{
    qCInfo(LOG_APP).noquote() << APP_NAME << "exited";
}

ApplicationUpdater *Application::updater()
{
    return &m_updater;
}

const QString Application::commitNumber()
{
    return APP_COMMIT;
}

bool Application::isDeveloperMode() const
{
    return m_isDeveloperMode;
}

Application::UpdateStatus Application::updateStatus() const
{
    return m_updateStatus;
}

void Application::selfUpdate()
{
    m_updater.installUpdate(m_updateRegistry.latestVersion());
}

void Application::checkForUpdates()
{
    if(m_updateStatus == UpdateStatus::Checking) {
        return;
    }

    setUpdateStatus(UpdateStatus::Checking);
    m_updater.reset();
    m_updateRegistry.check();
}

void Application::onMessageReceived()
{
    qCDebug(LOG_APP) << "Another instance was prevented from running";

    // Whoever opens the app again wants to see it
    if(auto *window = m_engine && !m_engine->rootObjects().isEmpty() ? qobject_cast<QQuickWindow*>(m_engine->rootObjects().first()) : nullptr) {
        window->showNormal();
        window->raise();
        window->requestActivate();
    }
}

void Application::onLatestVersionChanged()
{
    if(m_updateRegistry.state() == ApplicationUpdateRegistry::State::Ready && m_updater.canUpdate(m_updateRegistry.latestVersion())) {
        setUpdateStatus(UpdateStatus::CanUpdate);
    } else {
        setUpdateStatus(UpdateStatus::NoUpdates);
    }
}

void Application::onCurrentDeviceChanged()
{
    if(m_fileDialog.isOpen()) {
        m_fileDialog.close();
    }
}

void Application::initConnections()
{
    connect(this, &QtSingleApplication::messageReceived, this, &Application::onMessageReceived);
    connect(&m_updateRegistry, &Flipper::UpdateRegistry::latestVersionChanged, this, &Application::onLatestVersionChanged);
    connect(&m_backend, &ApplicationBackend::currentDeviceChanged, this, &Application::onCurrentDeviceChanged);
}

void Application::initCommandOptions()
{
    QCommandLineParser parser;

    const auto developerModeOption = QCommandLineOption({QStringLiteral("x"), QStringLiteral("developer-mode")}, QStringLiteral("Enable developer mode."));
    const auto usbLogLevelOption = QCommandLineOption({QStringLiteral("u"), QStringLiteral("usb-log-level")}, QStringLiteral("Set USB backend log level, 0 - none"), QStringLiteral("0"));

    const auto uiDirectoryOption = QCommandLineOption(QStringLiteral("ui-dir"), QStringLiteral("Load the UI from this source directory and reload it on every change."), QStringLiteral("directory"));

    parser.addOption(developerModeOption);
    parser.addOption(usbLogLevelOption);
    parser.addOption(uiDirectoryOption);
    parser.addVersionOption();
    parser.addHelpOption();

    parser.process(*this);

    m_isDeveloperMode |= parser.isSet(developerModeOption);
    m_uiDirectory = parser.value(uiDirectoryOption);

    if(parser.isSet(usbLogLevelOption)) {
        bool canConvert;
        const auto value = parser.value(usbLogLevelOption).toInt(&canConvert);
        if(!canConvert) {
            qCDebug(LOG_APP) << "USB log level has to be a non-negative number";
        } else {
            m_backend.deviceRegistry()->setBackendLogLevel(value);
        }
    }
}

void Application::initLogger()
{
    qInstallMessageHandler(Logger::messageOutput);
}

void Application::initStyles()
{
#ifdef Q_OS_LINUX
    setWindowIcon(QIcon(":/assets/icons/qFlipperAgent.ico"));
#endif

    QQuickWindow::setDefaultAlphaBuffer(true);
    QQuickWindow::setTextRenderType(QQuickWindow::NativeTextRendering);

#if QT_VERSION < 0x060000
    QQuickStyle::setStyle(":/styles/DefaultAmber");
#else
    QQuickStyle::setStyle("DefaultAmber");
#endif
}

void Application::initTranslations()
{
    QTranslator translator;
    const QStringList uiLanguages = QLocale::system().uiLanguages();

    for (const QString &locale : uiLanguages) {
        if (translator.load(":/i18n/" + QLocale(locale).name())) {
            installTranslator(&translator);
            break;
        }
    }
}

void Application::initQmlTypes()
{
    qmlRegisterType<ScreenCanvas>("QFlipper", 1, 0, "ScreenCanvas");

    qmlRegisterUncreatableType<BackendError>("QFlipper", 1, 0, "BackendError", QStringLiteral("This class is only a enum container"));
    qmlRegisterUncreatableType<InputEvent>("QFlipper", 1, 0, "InputEvent", QStringLiteral("This class is only a enum container"));
    qmlRegisterUncreatableType<ApplicationBackend>("QFlipper", 1, 0, "ApplicationBackend", QStringLiteral("This class is meant to be created from c++"));
    qmlRegisterUncreatableType<ApplicationUpdater>("QFlipper", 1, 0, "ApplicationUpdater", QStringLiteral("This class is meant to be created from c++"));

    registerSingleton("Logger", globalLogger);
    registerSingleton("Preferences", globalPrefs);
    registerSingleton("Backend", &m_backend);
    registerSingleton("Chat", &m_chat);
    registerSingleton("Metrics", &m_metrics);
    registerSingleton("Agents", m_agents.get());
    registerSingleton("AgentApps", m_agentApps.get());
    registerSingleton("WebLink", m_webLink.get());
    registerSingleton("App", this);
    registerSingleton("SystemFileDialog", &m_fileDialog);
}

void Application::initFonts()
{
    QFontDatabase::addApplicationFont(":/assets/fonts/haxrcorp-4089.ttf");
    QFontDatabase::addApplicationFont(":/assets/fonts/Born2bSportyV2.ttf");
    QFontDatabase::addApplicationFont(":/assets/fonts/ProggySquare.ttf");
    QFontDatabase::addApplicationFont(":/assets/fonts/ShareTech-Regular.ttf");
    QFontDatabase::addApplicationFont(":/assets/fonts/ShareTechMono-Regular.ttf");
}

void Application::initGUI()
{
    if(!loadUi()) {
        std::exit(-1);
    }

    if(!m_uiDirectory.isEmpty()) {
        initLiveReload();
    }
}

bool Application::loadUi()
{
    const auto fromDisk = !m_uiDirectory.isEmpty();
    const auto root = fromDisk ? QDir(m_uiDirectory).absolutePath() : QStringLiteral(":");

    auto engine = std::make_unique<QQmlApplicationEngine>();
    engine->addImportPath(root + QStringLiteral("/imports"));
    engine->addImportPath(root + QStringLiteral("/styles"));
    engine->rootContext()->setContextProperty("qVersionMajor", QT_VERSION_MAJOR);
    engine->rootContext()->setContextProperty("qVersionMinor", QT_VERSION_MINOR);
    engine->rootContext()->setContextProperty("qVersionPatch", QT_VERSION_PATCH);
    engine->load(fromDisk ? QUrl::fromLocalFile(root + QStringLiteral("/main.qml")) : QUrl(QStringLiteral("qrc:/main.qml")));

    if(engine->rootObjects().isEmpty()) {
        return false;
    }

    if(m_engine) {
        const auto *oldWindow = qobject_cast<QQuickWindow*>(m_engine->rootObjects().first());
        auto *newWindow = qobject_cast<QQuickWindow*>(engine->rootObjects().first());

        if(oldWindow && newWindow) {
            newWindow->setGeometry(oldWindow->geometry());
        }
    }

    m_engine = std::move(engine);
    return true;
}

void Application::initLiveReload()
{
    m_uiReloadTimer.setSingleShot(true);
    m_uiReloadTimer.setInterval(250);

    const auto schedule = [this]() { m_uiReloadTimer.start(); };
    connect(&m_uiWatcher, &QFileSystemWatcher::fileChanged, this, schedule);
    connect(&m_uiWatcher, &QFileSystemWatcher::directoryChanged, this, schedule);

    connect(&m_uiReloadTimer, &QTimer::timeout, this, [this]() {
        // Editors often replace files, which drops them from the watcher
        watchUiFiles();

        if(loadUi()) {
            qCInfo(LOG_APP) << "UI reloaded";
        } else {
            qCCritical(LOG_APP) << "UI has errors, keeping the last working version";
        }
    });

    watchUiFiles();
}

void Application::watchUiFiles()
{
    QStringList paths = {m_uiDirectory};
    QDirIterator it(m_uiDirectory, {QStringLiteral("*.qml"), QStringLiteral("qmldir")}, QDir::Files, QDirIterator::Subdirectories);

    while(it.hasNext()) {
        paths.append(it.next());
        paths.append(it.fileInfo().absolutePath());
    }

    paths.removeDuplicates();
    m_uiWatcher.addPaths(paths);
}

void Application::setUpdateStatus(UpdateStatus newUpdateStatus)
{
    if(newUpdateStatus == m_updateStatus) {
        return;
    }

    m_updateStatus = newUpdateStatus;
    emit updateStatusChanged();
}
