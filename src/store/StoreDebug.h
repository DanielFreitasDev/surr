#pragma once

#include <QLoggingCategory>

// Logging category of surr_store's own, which does not link surr_core (only
// Qt6::Core and Qt6::Sql). Same privacy rule: never the history text in the log.
Q_DECLARE_LOGGING_CATEGORY(SURR_STORE)
