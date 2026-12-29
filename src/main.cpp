#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>
#include <QCoreApplication>
#include "MachineStore.h"
#include "SessionHub.h"
#include "Theme.h"
#include <QCommandLineParser>
#include <QDir>
#include <QIcon>
#include <QLocalServer>
#include <QLockFile>
#include <QCryptographicHash>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QTextStream>

int main(int argc, char *argv[])
{
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM") && !qEnvironmentVariableIsEmpty("DISPLAY"))
        qputenv("QT_QPA_PLATFORM", "xcb");
    QGuiApplication app(argc, argv);
    app.setApplicationName("droid4linux");
    app.setOrganizationName("droid4linux");
    app.setApplicationVersion("0.2.2");
    app.setWindowIcon(QIcon(":/icons/box.png"));
    app.setQuitOnLastWindowClosed(false);
    QIcon::setFallbackThemeName("breeze");
    QQuickStyle::setStyle("Basic");
    QTranslator messages, qt;
    const auto language = QLocale::system().uiLanguages().value(0);
    const bool portuguese = QLocale(language).language() == QLocale::Portuguese;
    QLocale::setDefault(portuguese ? QLocale(QLocale::Portuguese, QLocale::Brazil)
                                   : QLocale(QLocale::English, QLocale::UnitedStates));
    if (portuguese) {
        if (qt.load("qtbase_pt_BR", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
            QCoreApplication::installTranslator(&qt);
        if (messages.load(":/i18n/pt.qm"))
            QCoreApplication::installTranslator(&messages);
    }
    QCommandLineParser cli;
    cli.addHelpOption();
    cli.addVersionOption();
    cli.addOption({"manager", QCoreApplication::translate("Emulator", "Open the instance manager.")});
    cli.addOption({"default", QCoreApplication::translate("Emulator", "Start the default instance.")});
    cli.addOption({"iso", QCoreApplication::translate("Emulator", "Start a temporary session."), QCoreApplication::translate("Emulator", "file")});
    cli.addOption({"memory", QCoreApplication::translate("Emulator", "Android memory in GiB (2–16)."), "GiB", "4"});
    cli.addOption({"cores", QCoreApplication::translate("Emulator", "Processor cores (2–16)."), QCoreApplication::translate("Emulator", "cores"), "4"});
    cli.addOption({"venus", QCoreApplication::translate("Emulator", "Enable experimental graphics.")});
    cli.addOption({"separate", QCoreApplication::translate("Emulator", "Keep the Android screen in a separate window.")});
    cli.addOption({"verify", QCoreApplication::translate("Emulator", "Check startup and exit. Requires --iso.")});
    cli.addOption({"smoke-test", QCoreApplication::translate("Emulator", "Check the interface without starting Android.")});
    cli.process(app);
    const int memory = cli.value("memory").toInt(), cores = cli.value("cores").toInt();
    const bool smoke = cli.isSet("smoke-test"), verify = cli.isSet("verify");
    const bool direct = cli.isSet("default"), temporary = cli.isSet("iso");
    if (memory < 2 || memory > 16 || cores < 2 || cores > 16
        || (verify && cli.value("iso").isEmpty()) || (direct && temporary))
        cli.showHelp(2);

    const auto dataRoot = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    SessionHub hub;
    QLocalServer server;
    std::unique_ptr<QLockFile> lock;
    if (!temporary && !smoke) {
        const auto socket = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/droid4linux-ui-" + QString::fromLatin1(QCryptographicHash::hash(dataRoot.toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
        server.setSocketOptions(QLocalServer::UserAccessOption);
        lock = std::make_unique<QLockFile>(socket + ".lock");
        if (!lock->tryLock()) {
            QLocalSocket existing;
            existing.connectToServer(socket);
            if (existing.waitForConnected(1000)) {
                existing.write(direct ? "start\n" : "show\n");
                existing.waitForBytesWritten(1000);
                return 0;
            }
            return 1;
        }
        QLocalServer::removeServer(socket);
        if (!server.listen(socket))
            return 1;
        QObject::connect(&server, &QLocalServer::newConnection, &hub, [&] {
            while (auto *client = server.nextPendingConnection()) {
                QObject::connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
                auto handle = [client, &hub] {
                    if (client->canReadLine()) {
                        emit hub.activate(client->readLine().trimmed() == "start");
                        client->disconnectFromServer();
                    }
                };
                QObject::connect(client, &QLocalSocket::readyRead, &hub, handle);
                handle();
            }
        });
    }
    const auto dir = dataRoot + "/droid4linux";
    QTemporaryDir scratch;
    MachineStore store(smoke || temporary ? scratch.path() : dir);
    const QVariantMap standalone{{"id", "temporary"}, {"name", "Android"},
        {"iso", QFileInfo(cli.value("iso")).absoluteFilePath()}, {"memory", memory}, {"cores", cores},
        {"separate", cli.isSet("separate")}, {"venus", cli.isSet("venus")}, {"resolution", "1280x720"}};
    Theme theme;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.setInitialProperties({{"store", QVariant::fromValue(&store)}, {"hub", QVariant::fromValue(&hub)},
        {"quickStart", direct}, {"temporary", temporary ? standalone : QVariantMap{}}});
    int result = 1;
    if (verify) {
        auto *vm = qobject_cast<VmManager *>(hub.session("temporary"));
        QObject::connect(vm, &VmManager::booted, &app, [&, vm](bool accelerated, qint64 milliseconds) {
            const bool displayReady = cli.isSet("separate") || vm->display();
            result = accelerated && vm->controlled() && displayReady && milliseconds < 30000 ? 0 : 1;
            QTextStream(stdout) << (result ? QCoreApplication::translate("Emulator", "Verification failed.") : QCoreApplication::translate("Emulator", "Verification passed.")) << Qt::endl;
            QTimer::singleShot(3000, vm, &VmManager::stop);
        });
        QObject::connect(vm, &VmManager::stopped, &app, [&] { app.exit(result); });
        QTimer::singleShot(60000, &app, [&, vm] {
            result = 1;
            if (vm->busy())
                vm->stop();
            else
                app.exit(1);
        });
    }
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    if (smoke)
        QTimer::singleShot(200, &app, [] { QCoreApplication::exit(0); });
    return app.exec();
}
