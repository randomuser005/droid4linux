#include "VmManager.h"

#include <QCommandLineParser>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QTextStream>

int main(int argc, char *argv[])
{
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM") && !qEnvironmentVariableIsEmpty("DISPLAY"))
        qputenv("QT_QPA_PLATFORM", "xcb");
    QGuiApplication app(argc, argv);
    app.setApplicationName("droid4linux");
    QQuickStyle::setStyle("Basic");
    QCommandLineParser cli;
    cli.addHelpOption();
    cli.addOption({"iso", "Iniciar uma sessão Live do Bliss OS.", "arquivo"});
    cli.addOption({"venus", "Ativar Venus experimental."});
    cli.addOption({"separate", "Manter a janela SDL separada."});
    cli.addOption({"verify", "Verificar o boot e encerrar. Requer --iso."});
    cli.addOption({"smoke-test", "Validar a interface sem iniciar uma VM."});
    cli.process(app);
    const bool verify = cli.isSet("verify");
    if (verify && cli.value("iso").isEmpty())
        cli.showHelp(2);

    VmManager vm(!cli.isSet("separate"));
    QQmlApplicationEngine engine;
    const QUrl iso = cli.isSet("iso") ? QUrl::fromLocalFile(QFileInfo(cli.value("iso")).absoluteFilePath()) : QUrl();
    engine.setInitialProperties({{"vm", QVariant::fromValue(&vm)}, {"iso", iso},
                                 {"useVenus", cli.isSet("venus")}});
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    if (cli.isSet("smoke-test")) {
        QTimer::singleShot(150, &app, &QCoreApplication::quit);
        return app.exec();
    }
    QObject::connect(&vm, &VmManager::probed, &app, [&] {
        QTextStream(stdout) << vm.report() << Qt::endl;
        if (!iso.isEmpty())
            vm.start(iso, cli.isSet("venus"), 4096, 4);
    });
    int result = 1;
    if (verify) {
        QObject::connect(&vm, &VmManager::booted, &app, [&](bool accelerated, qint64 milliseconds) {
            const bool displayReady = cli.isSet("separate") || vm.display();
            result = accelerated && vm.controlled() && displayReady && milliseconds < 30000 ? 0 : 1;
            QTextStream(stdout) << (result ? "Verificação falhou." : "Verificação aprovada.") << Qt::endl;
            QTimer::singleShot(3000, &vm, &VmManager::stop);
        });
        QObject::connect(&vm, &VmManager::stopped, &app, [&] { app.exit(result); });
        QTimer::singleShot(60000, &app, [&] {
            qWarning() << "Verificação excedeu 60 segundos.";
            result = 1;
            if (vm.busy())
                vm.stop();
            else
                app.exit(1);
        });
    }
    return app.exec();
}
