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
 * Assembly of the services from the surrrc and KWallet, in one place: the
 * daemon, the window (History, File, Post-processing) and the command line
 * assemble them the same way.
 */
namespace Services {

/// The Vocabulary as the cloud receives it: the text (Vocabulary and custom
/// words, separated by commas) and the terms, one by one.
struct Vocabulary {
    QString text;
    QStringList terms;
};
Vocabulary vocabulary(const Settings &settings);

/// Where the cloud key came from.
enum class KeySource {
    None,
    Own,         ///< saved on the Transcription screen
    Environment, ///< `GROQ_API_KEY`
    Borrowed,    ///< borrowed from Post-processing, for the same provider
};
struct ProviderKey {
    QString key;
    KeySource source = KeySource::None;
};

/**
 * The cloud key for @p provider: its own (on Groq, the environment variable
 * comes first) or, without it, the one from Post-processing for the same
 * provider. It is only borrowed at the official address: with the address
 * changed in Post-processing, the key there was made for another host.
 * Custom and own server never borrow: the address is the user's.
 */
ProviderKey transcriptionKey(const QString &provider, const Settings &settings, const SecretStore &secrets);

/// The key that Post-processing for @p llmProvider borrows from
/// Transcription, by the same rule (empty if there is none). Only
/// Transcription's own key: a borrowed one never comes back borrowed.
QString transcriptionKeyForLlm(const QString &llmProvider, const Settings &settings, const SecretStore &secrets);

/// The chosen cloud provider (`cloudProvider`). An id outside the catalog
/// (hand-edited surrrc, or from a future version) falls to Groq, as always.
QString cloudProviderId(const Settings &settings);

/// Configures @p provider for the catalog provider @p providerId with what is
/// stored: address, key, model (@p model, if given, beats the stored one) and
/// Vocabulary. The daemon reuses the same object.
void configureCloud(CloudProvider *provider, const QString &providerId, const QString &model,
                    const Settings &settings, const SecretStore &secrets);

/// The transcription service @p providerId (empty = the surrrc's), already
/// with address, key or model. @p model is the local or the cloud model;
/// empty, the stored one applies. @p wholeFile says whether it handles long
/// audio on its own (the local one). Returns null and explains in @p problem
/// if it cannot.
ITranscriptionProvider *makeTranscriber(const QString &providerId, const QString &model, Settings &settings,
                                        SecretStore &secrets, QNetworkAccessManager *nam, QObject *parent,
                                        bool *wholeFile = nullptr, QString *problem = nullptr);
/// The configured post-processing, with the key read from KWallet now.
PostProcessConfig postProcessConfig(Settings &settings, SecretStore &secrets);

} // namespace Services

} // namespace surr
