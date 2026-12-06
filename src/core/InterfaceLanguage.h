#pragma once

#include <QString>
#include <QStringList>

namespace surr {

/**
 * The language of the user interface: settings window, tray menu, capsule,
 * notifications and command-line help.
 *
 * Source strings are US English, wrapped in KI18n's `i18n()`; Brazilian
 * Portuguese and Spanish come from the gettext catalogs in `po/`. The choice is
 * stored in `App/interfaceLanguage` as one of the codes below.
 */
namespace InterfaceLanguage {

/// Follow the desktop's language (LANGUAGE/LANG). The default.
inline constexpr char16_t System[] = u"system";

/// The codes the settings page offers, in the order it shows them.
QStringList supportedCodes();

/// `code` if it is one of `supportedCodes()`, otherwise `System`. Keeps a
/// hand-edited or future value from breaking the interface.
QString normalized(const QString &code);

/**
 * The gettext language list for `code`: empty for `System` (KI18n then follows
 * the environment), `{"pt_BR"}`, `{"es"}` or `{"en_US"}`. English has no
 * catalog, so asking for it falls back to the English source strings.
 */
QStringList gettextLanguages(const QString &code);

/**
 * Registers the catalog folder that ships next to the binary
 * (`<bin>/../share/locale`), so a development build or a `~/.local` install
 * finds its own translations, not an older copy under `/usr/share/locale`.
 * Call once, after the application object exists.
 */
void registerCatalogs();

/**
 * Switches every later `i18n()` call to `code` and posts a
 * QEvent::LanguageChange, which re-evaluates the QML bindings that use
 * `KI18n.i18n()` (KLocalizedQmlContext). Returns true if the language changed.
 */
bool apply(const QString &code);

/**
 * False when the system's messages locale is C/POSIX and no other UTF-8 locale
 * is installed: gettext then cannot translate at all, and the interface stays
 * in English whatever the choice (a bare container, not a desktop).
 */
bool canTranslate();

} // namespace InterfaceLanguage
} // namespace surr
