#include "appsettings.h"
#include "i18n.h"
#include "mainwindow.h"
#include "simulation.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>

#ifdef Q_OS_WASM
#include <QFont>
#include <QFontDatabase>
#include <QScreen>

// Qt for WebAssembly は DejaVu しか同梱していないので、そのままだと日本語が
// 豆腐になる。UI と翻訳で使う文字だけに絞ったフォントを読み込む
// （resources/fonts/、tools/subset_font.py で生成）。
static void loadJapaneseFont(QApplication &app)
{
    const int id = QFontDatabase::addApplicationFont(
        QStringLiteral(":/fonts/NotoSansJP-subset.ttf"));
    if (id < 0) {
        qWarning("failed to load the bundled Japanese font");
        return;
    }
    const QStringList families = QFontDatabase::applicationFontFamilies(id);
    if (families.isEmpty())
        return;

    QFont font = app.font();
    font.setFamily(families.first());
    app.setFont(font);
}
#endif

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("three-body"));
    app.setApplicationName(QStringLiteral("ThreeBody"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setStyle(QStringLiteral("Fusion"));
    app.setWindowIcon(QIcon(QStringLiteral(":/app.ico")));

#ifdef Q_OS_WASM
    loadJapaneseFont(app);
#endif

    // 前回選ばれた言語を復元してから UI 文字列を組み立てる。
    // 設定がなければシステムのロケールに従う。
    i18n::install(AppSettings().value(QStringLiteral("language"),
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
#ifdef Q_OS_WASM
    // ブラウザの表示領域いっぱいに広げ、リサイズにも追従する
    // （Qt for WebAssembly はウィンドウを自動では追従させない）。
    if (QScreen *screen = app.primaryScreen()) {
        window.setGeometry(screen->geometry());
        QObject::connect(screen, &QScreen::geometryChanged, &window,
                         [&window](const QRect &g) { window.setGeometry(g); });
    }
#endif
    window.show();

    return app.exec();
}
