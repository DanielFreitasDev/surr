#pragma once

#include "PostProcessor.h"

#include <QString>

class QNetworkAccessManager;
class QObject;

namespace surr {

class ITranscriptionProvider;
class Settings;
class SecretStore;

/**
 * Montagem dos serviços a partir do surrrc e do KWallet, num lugar só: o
 * daemon, a janela (Histórico, Arquivo, Pós-processamento) e a linha de
 * comando montam igual.
 */
namespace Services {

/// O serviço de transcrição @p providerId (vazio = o do surrrc), já com
/// endereço, chave ou modelo. @p wholeFile diz se ele dá conta de áudio longo
/// sozinho (o local). Devolve nulo e explica em @p problem se não der.
ITranscriptionProvider *makeTranscriber(const QString &providerId, const QString &localModel, Settings &settings,
                                        SecretStore &secrets, QNetworkAccessManager *nam, QObject *parent,
                                        bool *wholeFile = nullptr, QString *problem = nullptr);

/// O pós-processamento configurado, com a chave lida do KWallet agora.
PostProcessConfig postProcessConfig(Settings &settings, SecretStore &secrets);

} // namespace Services
} // namespace surr
