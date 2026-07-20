#include "i18n.h"

#include <QCoreApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

namespace {

// ソース中の文字列そのものが英語なので、"en" では翻訳を読み込まない。
constexpr char kSourceLanguage[] = "en";

QTranslator *g_appTranslator = nullptr; // このアプリの翻訳
QTranslator *g_qtTranslator = nullptr;  // Qt 標準ダイアログなどの翻訳
QString g_requested = QString::fromLatin1(i18n::kSystemLanguage);

void removeTranslator(QTranslator *&translator)
{
    if (!translator)
        return;
    QCoreApplication::removeTranslator(translator);
    delete translator;
    translator = nullptr;
}

} // namespace

QStringList i18n::supportedLanguages()
{
    return {QStringLiteral("en"), QStringLiteral("ja")};
}

QString i18n::nativeName(const QString &code)
{
    if (code == QLatin1String("ja"))
        return QStringLiteral("日本語");
    if (code == QLatin1String("en"))
        return QStringLiteral("English");
    return code;
}

QString i18n::systemLanguage()
{
    const QString language = QLocale::system().name().section(QLatin1Char('_'), 0, 0);
    return supportedLanguages().contains(language) ? language
                                                   : QString::fromLatin1(kSourceLanguage);
}

QString i18n::install(const QString &code)
{
    g_requested = code;
    const QString language = code.isEmpty() ? systemLanguage() : code;

    removeTranslator(g_appTranslator);
    removeTranslator(g_qtTranslator);

    if (language == QLatin1String(kSourceLanguage))
        return language;

    auto *appTranslator = new QTranslator;
    if (appTranslator->load(QStringLiteral(":/i18n/three-body_%1.qm").arg(language))) {
        QCoreApplication::installTranslator(appTranslator);
        g_appTranslator = appTranslator;
    } else {
        delete appTranslator;
    }

    // Qt 自身の翻訳。デプロイに含まれないこともあるので、失敗しても無視する。
    auto *qtTranslator = new QTranslator;
    if (qtTranslator->load(QStringLiteral("qtbase_%1").arg(language),
                           QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
        QCoreApplication::installTranslator(qtTranslator);
        g_qtTranslator = qtTranslator;
    } else {
        delete qtTranslator;
    }

    return language;
}

QString i18n::requestedLanguage()
{
    return g_requested;
}
