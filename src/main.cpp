#include "i18n.h"
#include "mainwindow.h"
#include "simulation.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QSettings>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("three-body"));
    app.setApplicationName(QStringLiteral("ThreeBody"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setStyle(QStringLiteral("Fusion"));
    app.setWindowIcon(QIcon(QStringLiteral(":/app.ico")));

    // 前回選ばれた言語を復元してから UI 文字列を組み立てる。
    // 設定がなければシステムのロケールに従う。
    i18n::install(QSettings().value(QStringLiteral("language"),
                                    QString::fromLatin1(i18n::kSystemLanguage))
                      .toString());

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QCoreApplication::translate("main", "Real-time gravitational N-body simulation"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption presetOption(
        {QStringLiteral("p"), QStringLiteral("preset")},
        QCoreApplication::translate("main", "Initial conditions (%1)")
            .arg(Simulation::presetKeys().join(QStringLiteral(", "))),
        QStringLiteral("name"));
    QCommandLineOption countOption(
        {QStringLiteral("n"), QStringLiteral("bodies")},
        QCoreApplication::translate("main", "Number of bodies (ring and random only)"),
        QStringLiteral("count"));
    QCommandLineOption integratorOption(
        {QStringLiteral("i"), QStringLiteral("integrator")},
        QCoreApplication::translate("main", "Integrator (%1)")
            .arg(Simulation::integratorKeys().join(QStringLiteral(", "))),
        QStringLiteral("name"));
    QCommandLineOption languageOption(
        {QStringLiteral("l"), QStringLiteral("lang")},
        QCoreApplication::translate("main", "UI language (%1, or system)")
            .arg(i18n::supportedLanguages().join(QStringLiteral(", "))),
        QStringLiteral("code"));
    parser.addOption(presetOption);
    parser.addOption(countOption);
    parser.addOption(integratorOption);
    parser.addOption(languageOption);
    parser.process(app);

    if (parser.isSet(languageOption)) {
        QString code = parser.value(languageOption).trimmed().toLower();
        if (code == QLatin1String("system"))
            code = QString::fromLatin1(i18n::kSystemLanguage);
        if (!code.isEmpty() && !i18n::supportedLanguages().contains(code)) {
            qWarning("unknown language: %s", qPrintable(parser.value(languageOption)));
            return 1;
        }
        // コマンドラインでの指定はその場限りにして、保存された設定は変えない。
        i18n::install(code);
    }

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
