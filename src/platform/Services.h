#pragma once

#include "PostProcessor.h"

#include <QString>
#include <QStringList>

class QNetworkAccessManager;
class QObject;

namespace surr {

class CloudProvider;
class ITranscriptionProvider;
class Settings;
class SecretStore;

/**
 * Montagem dos serviços a partir do surrrc e do KWallet, num lugar só: o
 * daemon, a janela (Histórico, Arquivo, Pós-processamento) e a linha de
 * comando montam igual.
 */
namespace Services {

/// O Vocabulário como a nuvem recebe: o texto (Vocabulário e palavras
/// personalizadas, separados por vírgula) e os termos, um a um.
struct Vocabulary {
    QString text;
    QStringList terms;
};
Vocabulary vocabulary(const Settings &settings);

/// De onde veio a chave da nuvem.
enum class KeySource {
    None,
    Own,         ///< salva na tela de Transcrição
    Environment, ///< `GROQ_API_KEY`
    Borrowed,    ///< emprestada do Pós-processamento, do mesmo provedor
};
struct ProviderKey {
    QString key;
    KeySource source = KeySource::None;
};

/**
 * A chave da nuvem para @p provider: a própria (na Groq, a variável de
 * ambiente na frente) ou, sem ela, a do Pós-processamento do mesmo provedor.
 * Só se empresta no endereço oficial: com endereço trocado no
 * Pós-processamento, a chave de lá foi feita para outro host. Personalizado e
 * servidor próprio nunca emprestam: o endereço é do usuário.
 */
ProviderKey transcriptionKey(const QString &provider, const Settings &settings, const SecretStore &secrets);

/// A chave que o Pós-processamento de @p llmProvider pega emprestada da
/// Transcrição, pela mesma regra (vazia se não houver). Só a chave própria da
/// Transcrição: uma emprestada nunca volta emprestada.
QString transcriptionKeyForLlm(const QString &llmProvider, const Settings &settings, const SecretStore &secrets);

/// O provedor da nuvem escolhido (`cloudProvider`). Um id fora do catálogo
/// (surrrc editado à mão, ou de uma versão futura) cai na Groq, como sempre.
QString cloudProviderId(const Settings &settings);

/// Configura @p provider para o provedor @p providerId do catálogo com o que
/// está gravado: endereço, chave, modelo (@p model, se vier, vence o
/// gravado) e Vocabulário. O daemon reaproveita o mesmo objeto.
void configureCloud(CloudProvider *provider, const QString &providerId, const QString &model,
                    const Settings &settings, const SecretStore &secrets);

/// O serviço de transcrição @p providerId (vazio = o do surrrc), já com
/// endereço, chave ou modelo. @p model é o modelo local ou o da nuvem; vazio,
/// vale o gravado. @p wholeFile diz se ele dá conta de áudio longo sozinho (o
/// local). Devolve nulo e explica em @p problem se não der.
ITranscriptionProvider *makeTranscriber(const QString &providerId, const QString &model, Settings &settings,
                                        SecretStore &secrets, QNetworkAccessManager *nam, QObject *parent,
                                        bool *wholeFile = nullptr, QString *problem = nullptr);
/// O pós-processamento configurado, com a chave lida do KWallet agora.
PostProcessConfig postProcessConfig(Settings &settings, SecretStore &secrets);

} // namespace Services

} // namespace surr
