#pragma once

#include <QLoggingCategory>

// Categoria própria do surr_store, que não linka o surr_core (só Qt6::Core e
// Qt6::Sql). Mesma regra de privacidade: nunca o texto do histórico no log.
Q_DECLARE_LOGGING_CATEGORY(SURR_STORE)
