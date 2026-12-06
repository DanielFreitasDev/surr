#pragma once

#include <QLoggingCategory>

/**
 * Log categories.
 *
 * Privacy rule, valid for all of them: never log the transcribed text, audio
 * samples, API keys or restore tokens. Sizes, durations and error codes are
 * what can be logged.
 *
 * Enable in development with:
 *   QT_LOGGING_RULES="surr.*.debug=true" ./surr
 */
Q_DECLARE_LOGGING_CATEGORY(SURR_APP)
Q_DECLARE_LOGGING_CATEGORY(SURR_AUDIO)
Q_DECLARE_LOGGING_CATEGORY(SURR_NET)
Q_DECLARE_LOGGING_CATEGORY(SURR_PORTAL)
Q_DECLARE_LOGGING_CATEGORY(SURR_SHORTCUT)
Q_DECLARE_LOGGING_CATEGORY(SURR_INJECT)
Q_DECLARE_LOGGING_CATEGORY(SURR_UI)
Q_DECLARE_LOGGING_CATEGORY(SURR_ENGINE)
Q_DECLARE_LOGGING_CATEGORY(SURR_TEXT)
