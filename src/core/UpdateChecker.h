#pragma once

#include "ReleaseManifest.h"

#include <QObject>
#include <QStringList>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;

namespace surr {

/// De onde vêm as versões e como conferi-las.
struct UpdateSource {
    QUrl releasesUrl;           ///< …/surr/releases
    QStringList allowedHosts;   ///< valem também em cada redirecionamento
    QString keyring;            ///< chaveiro com a chave pública das releases
    QStringList trustedFingerprints;
    QString gpgv = QStringLiteral("/usr/bin/gpgv");
    int timeoutMs = 30'000;
    /// Só o pacote de teste, que aponta para um servidor em 127.0.0.1, usa http.
    bool allowLoopbackHttp = false;

    /// A fonte deste build (SURR_UPDATE_* do surr_config.h): o chaveiro
    /// instalado ou, no build de desenvolvimento, o do fonte.
    static UpdateSource builtin();
    QUrl latestManifestUrl() const;
    QUrl manifestUrl(const QString &appVersion) const;
    QUrl packageUrl(const ReleaseManifest &manifest) const;
    /// A página da release, para "Ver novidades".
    QUrl releasePage(const QString &appVersion) const;
};

/// Um manifesto cuja assinatura conferiu, com os bytes exatos que foram
/// assinados: são eles que vão ao ajudante root, que confere de novo.
struct VerifiedRelease {
    ReleaseManifest manifest;
    QByteArray manifestBytes;
    QByteArray signatureBytes;
};

struct UpdateCheck {
    enum class Outcome { UpToDate, Available, Failed };
    Outcome outcome = Outcome::Failed;
    QString latestVersion;   ///< a versão do aplicativo que a release anuncia
    VerifiedRelease release; ///< em Available: conferida pela assinatura
    QString code;            ///< em Failed: estável (log, D-Bus)
    QString message;         ///< em Failed: frase para a tela
};

/**
 * Pergunta à release qual é a versão mais nova e confere a assinatura antes de
 * acreditar nela.
 *
 * As regras de rede são as do `ModelDownloader`: só https e só os hosts
 * permitidos, inclusive em cada redirecionamento (o `latest/download/…` do
 * GitHub passa por dois), resposta pequena e com prazo, e o proxy da
 * aplicação. A assinatura passa pelo `gpgv` (o mesmo do APT), com o chaveiro
 * do pacote e as impressões digitais fixas no binário.
 */
class UpdateChecker : public QObject
{
    Q_OBJECT
public:
    explicit UpdateChecker(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~UpdateChecker() override;

    void setSource(const UpdateSource &source);
    const UpdateSource &source() const;

    using Done = std::function<void(const UpdateCheck &)>;

    /**
     * Há versão mais nova que @p installedVersion? Versão Debian ("0.9.0-1",
     * do pacote instalado) compara com a do pacote da release; versão do
     * aplicativo ("0.9.0", compilado) compara com a do aplicativo.
     *
     * Sem versão maior, é um pedido só. A assinatura só é baixada para
     * conferir uma versão nova, antes de qualquer aviso.
     */
    void check(const QString &installedVersion, Done done);
    /// O manifesto assinado de uma versão publicada: o da volta.
    void fetchRelease(const QString &appVersion, Done done);
    /// Abandona o que estiver em curso; o callback não é chamado.
    void cancel();

private:
    /// Roda o gpgv; @p done recebe vazio (vale), o motivo da recusa, ou
    /// "gpgv: …" quando o próprio gpgv não rodou.
    void verify(const QByteArray &manifest, const QByteArray &signature, std::function<void(const QString &)> done);

    struct Private;
    Private *d;
};

} // namespace surr
