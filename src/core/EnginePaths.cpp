#include "EnginePaths.h"

#include "surr_config.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QStandardPaths>

namespace surr::EnginePaths {

namespace {
QString firstExisting(const QStringList &candidates, bool executable)
{
    for (const QString &c : candidates) {
        const QFileInfo fi(c);
        if (!c.isEmpty() && fi.exists() && (!executable || fi.isExecutable())) {
            return fi.absoluteFilePath();
        }
    }
    return {};
}
} // namespace

QString engine()
{
    return firstExisting({qEnvironmentVariable("SURR_ENGINE"),
                          QCoreApplication::applicationDirPath() + QStringLiteral("/surr-engine"),
                          QStringLiteral(SURR_ENGINE_INSTALLED)},
                         true);
}

QString vadModel()
{
    return firstExisting({qEnvironmentVariable("SURR_VAD_MODEL"), QStringLiteral(SURR_VAD_MODEL_INSTALLED),
                          QStringLiteral(SURR_VAD_MODEL_SOURCE)},
                         false);
}

QString sampleClip()
{
    return firstExisting({QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                 QStringLiteral("surr/clips/sample-ptbr.wav")),
                          QStringLiteral(SURR_DATA_SOURCE_DIR "/clips/sample-ptbr.wav")},
                         false);
}

} // namespace surr::EnginePaths
