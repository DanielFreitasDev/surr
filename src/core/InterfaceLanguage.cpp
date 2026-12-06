#include "InterfaceLanguage.h"

#include <KLocalizedString>

#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFileInfo>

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

} // namespace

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
