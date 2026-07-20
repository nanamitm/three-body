#include "mainwindow.h"
#include "simulation.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ThreeBody"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setStyle(QStringLiteral("Fusion"));
    app.setWindowIcon(QIcon(QStringLiteral(":/app.ico")));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QCoreApplication::translate("main", "重力多体系のリアルタイムシミュレーション"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption presetOption(
        {QStringLiteral("p"), QStringLiteral("preset")},
        QCoreApplication::translate("main", "起動時の初期条件 (%1)")
            .arg(Simulation::presetKeys().join(QStringLiteral(", "))),
        QStringLiteral("name"));
    QCommandLineOption countOption(
        {QStringLiteral("n"), QStringLiteral("bodies")},
        QCoreApplication::translate("main", "天体数（ring / random のみ有効）"),
        QStringLiteral("count"));
    QCommandLineOption integratorOption(
        {QStringLiteral("i"), QStringLiteral("integrator")},
        QCoreApplication::translate("main", "積分器 (%1)")
            .arg(Simulation::integratorKeys().join(QStringLiteral(", "))),
        QStringLiteral("name"));
    parser.addOption(presetOption);
    parser.addOption(countOption);
    parser.addOption(integratorOption);
    parser.process(app);

    std::optional<Simulation::Preset> preset;
    if (parser.isSet(presetOption)) {
        preset = Simulation::presetFromKey(parser.value(presetOption));
        if (!preset) {
            qWarning("unknown preset: %s", qPrintable(parser.value(presetOption)));
            return 1;
        }
    }

    std::optional<int> bodyCount;
    if (parser.isSet(countOption)) {
        bool ok = false;
        const int n = parser.value(countOption).toInt(&ok);
        if (!ok || n < 2) {
            qWarning("invalid body count: %s", qPrintable(parser.value(countOption)));
            return 1;
        }
        bodyCount = n;
    }

    std::optional<Simulation::Integrator> integrator;
    if (parser.isSet(integratorOption)) {
        integrator = Simulation::integratorFromKey(parser.value(integratorOption));
        if (!integrator) {
            qWarning("unknown integrator: %s", qPrintable(parser.value(integratorOption)));
            return 1;
        }
    }

    MainWindow window;
    window.applyStartupOptions(preset, bodyCount, integrator);
    window.show();

    return app.exec();
}
