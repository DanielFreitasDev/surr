#pragma once

#include <QString>

namespace surr::EnginePaths {

/**
 * Where `surr-engine` is. Order: `$SURR_ENGINE`; next to the running
 * executable (the development build case, `build/bin`); the installed path
 * (libexec). Returns empty if none exists.
 */
QString engine();

/**
 * The VAD model. Order: `$SURR_VAD_MODEL`; the installed one
 * (`share/surr/models`); the one in the source tree (development).
 */
QString vadModel();

/// A short built-in speech clip, for the "Test" button of Local mode.
QString sampleClip();

} // namespace surr::EnginePaths
