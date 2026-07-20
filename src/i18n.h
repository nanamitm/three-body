#pragma once

#include <QString>
#include <QStringList>

// UI 言語の切り替え。翻訳は .qm としてリソースに埋め込まれている。
namespace i18n {

// 空文字はシステムのロケールに従うことを表す。
inline constexpr char kSystemLanguage[] = "";

// 翻訳を用意している言語コード（ソース言語の "en" を含む）。
QStringList supportedLanguages();

// 言語コードをその言語自身での表記にする（"ja" → "日本語"）。
QString nativeName(const QString &code);

// システムロケールから、対応している言語コードを選ぶ。
QString systemLanguage();

// 指定した言語の翻訳を読み込む。空文字ならシステムロケールに従う。
// 実際に適用された言語コードを返す。
QString install(const QString &code);

// install() に渡された値（空文字ならシステム追従）。
QString requestedLanguage();

} // namespace i18n
