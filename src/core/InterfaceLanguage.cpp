#include "InterfaceLanguage.h"

#include <KLocalizedString>

#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFileInfo>

#include <clocale>

namespace surr::InterfaceLanguage {

namespace {

/// The domain of every catalog of the app (`po/<lang>/surr.po`).
constexpr char kDomain[] = "surr";

/// The list last given to KI18n, so a reload with the same choice does not
/// re-evaluate every binding of the open windows for nothing.
QStringList &current()
{
    static QStringList languages{QStringLiteral("\x01unset")};
    return languages;
}

/// True when LC_MESSAGES is the C/POSIX locale (also C.UTF-8). GNU gettext
/// then ignores LANGUAGE and every catalog: KI18n returns the English source
/// whatever language was chosen. Measured on 2026-12-06: with LC_ALL=C.UTF-8
/// (what debhelper sets for the test suite) pt_BR came out in English.
bool messagesLocaleIsC()
{
    const char *current = std::setlocale(LC_MESSAGES, nullptr);
    const QByteArray name = current ? QByteArray(current) : QByteArrayLiteral("C");
    return name == "C" || name == "POSIX" || name.startsWith("C.") || name.startsWith("POSIX.");
}

/**
 * Makes gettext honor the chosen language on a C/POSIX system: switches only
 * LC_MESSAGES (numbers, dates and sorting keep the system's rules) to any
 * installed UTF-8 locale; LANGUAGE, which KI18n sets, then picks the catalog.
 * Without one installed, translations are impossible; canTranslate() says so.
 */
void ensureMessagesLocale(const QStringList &languages)
{
    if (languages.isEmpty() || !messagesLocaleIsC()) {
        return;
    }
    QList<QByteArray> candidates;
    for (const QString &code : languages) {
        candidates << code.toLatin1() + ".UTF-8";
    }
    candidates << QByteArrayLiteral("en_US.UTF-8") << QByteArrayLiteral("en_GB.UTF-8")
               << QByteArrayLiteral("pt_BR.UTF-8") << QByteArrayLiteral("es_ES.UTF-8")
               << QByteArrayLiteral("de_DE.UTF-8") << QByteArrayLiteral("fr_FR.UTF-8");
    for (const QByteArray &candidate : std::as_const(candidates)) {
        if (std::setlocale(LC_MESSAGES, candidate.constData())) {
            return;
        }
    }
}

} // namespace

bool canTranslate()
{
    return !messagesLocaleIsC();
}

QStringList supportedCodes()
{
    return {QString::fromUtf16(System), QStringLiteral("en_US"), QStringLiteral("pt_BR"),
            QStringLiteral("es")};
}

QString normalized(const QString &code)
{
    return supportedCodes().contains(code) ? code : QString::fromUtf16(System);
}

QStringList gettextLanguages(const QString &code)
{
    const QString c = normalized(code);
    if (c == QString::fromUtf16(System)) {
        return {};
    }
    return {c};
}

void registerCatalogs()
{
    const QString dir = QDir::cleanPath(QCoreApplication::applicationDirPath()
                                        + QStringLiteral("/../share/locale"));
    if (QFileInfo(dir + QStringLiteral("/pt_BR/LC_MESSAGES/surr.mo")).isFile()) {
        KLocalizedString::addDomainLocaleDir(kDomain, dir);
    }
}

bool apply(const QString &code)
{
    const QStringList languages = gettextLanguages(code);
    if (languages == current()) {
        return false;
    }
    current() = languages;
    ensureMessagesLocale(languages);
    if (languages.isEmpty()) {
        KLocalizedString::clearLanguages();
    } else {
        KLocalizedString::setLanguages(languages);
    }
    if (QCoreApplication *app = QCoreApplication::instance()) {
        QCoreApplication::postEvent(app, new QEvent(QEvent::LanguageChange));
    }
    return true;
}

} // namespace surr::InterfaceLanguage
