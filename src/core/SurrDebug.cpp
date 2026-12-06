#include "SurrDebug.h"

// Everything defaults to QtInfoMsg: an application that stays open all day
// must not fill the journal with debugging detail.
Q_LOGGING_CATEGORY(SURR_APP, "surr.app", QtInfoMsg)
Q_LOGGING_CATEGORY(SURR_AUDIO, "surr.audio", QtInfoMsg)
Q_LOGGING_CATEGORY(SURR_NET, "surr.net", QtInfoMsg)
Q_LOGGING_CATEGORY(SURR_PORTAL, "surr.portal", QtInfoMsg)
Q_LOGGING_CATEGORY(SURR_SHORTCUT, "surr.shortcut", QtInfoMsg)
Q_LOGGING_CATEGORY(SURR_INJECT, "surr.inject", QtInfoMsg)
Q_LOGGING_CATEGORY(SURR_UI, "surr.ui", QtInfoMsg)
Q_LOGGING_CATEGORY(SURR_ENGINE, "surr.engine", QtInfoMsg)
Q_LOGGING_CATEGORY(SURR_TEXT, "surr.text", QtInfoMsg)
