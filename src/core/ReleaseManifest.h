#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <optional>

namespace surr {

/**
 * O que uma release publica para a atualização: o manifesto
 * `surr-atualizacao.json`, assinado em `surr-atualizacao.json.sig`.
 *
 * O `SHA256SUMS` sozinho não serve: não diz o tamanho, e o `ModelDownloader`
 * só baixa sabendo tamanho e soma (espaço em disco, retomada, corte de quem
 * manda mais do que devia). O manifesto é gerado pelo
 * `tools/atualizacao/manifesto.sh` a partir do `.deb` publicado.
 *
 * O daemon (verificação e download) e o ajudante root (`helper/`) compilam
 * este mesmo arquivo: os dois lados nunca discordam do formato.
 */
struct ReleaseManifest {
    /// O único formato que esta versão entende. Campo novo que não mude o
    /// sentido dos antigos entra sem mudar o número.
    static constexpr int kFormat = 1;
    /// Maior manifesto aceito (o de verdade tem uns 300 bytes).
    static constexpr qint64 kMaxBytes = 16 * 1024;
    /// Maior pacote aceito (o 0.8.1 tem 8,1 MB).
    static constexpr qint64 kMaxPackageBytes = 256LL * 1024 * 1024;

    QString version;        ///< versão do aplicativo: "0.9.1"
    QString packageFile;    ///< "surr_0.9.1-1_amd64.deb"
    QString packageVersion; ///< versão Debian: "0.9.1-1"
    QString architecture;   ///< "amd64"
    QString sha256;         ///< 64 dígitos hexadecimais minúsculos
    qint64 bytes = 0;

    /// Lê e confere. Em erro, devolve vazio e diz o motivo em @p error.
    static std::optional<ReleaseManifest> parse(const QByteArray &json, QString *error = nullptr);
};

namespace ReleaseFormat {

/// Compara versões no padrão Debian (época, versão do autor, revisão), com o
/// algoritmo do dpkg: o til ordena antes de tudo (`0.9.0~teste1 < 0.9.0`) e os
/// números valem pelo valor (`0.10.0 > 0.9.0`). Negativo, zero ou positivo.
int compareVersions(const QString &a, const QString &b);

/// Versão Debian bem formada: época opcional, versão do autor começando por
/// dígito, revisão opcional; só os caracteres que o Debian permite.
bool isValidVersion(const QString &version);

/// A versão do autor, sem época e sem revisão: "1:0.9.1-2" → "0.9.1".
QString upstreamVersion(const QString &debianVersion);

/// O que o `gpgv --status-fd 1` disse de uma assinatura.
struct SignatureCheck {
    bool valid = false;
    QString fingerprint; ///< da chave que assinou, em maiúsculas
    QString problem;     ///< por que não vale, em uma frase
};

/**
 * Confere a saída de status do `gpgv`. Vale só com saída 0, uma assinatura
 * `VALIDSIG` de uma impressão digital de @p trustedFingerprints e nenhuma
 * assinatura ruim, vencida, revogada ou ilegível no mesmo arquivo.
 */
SignatureCheck checkGpgvStatus(int exitCode, const QByteArray &status, const QStringList &trustedFingerprints);

/// Impressão digital sem espaços e em maiúsculas (40 dígitos hexadecimais),
/// ou vazio se não for uma.
QString normalizeFingerprint(const QString &fingerprint);

/// SHA-256 do arquivo em hexadecimal minúsculo, lido aos pedaços; vazio se
/// não der para ler.
QString sha256OfFile(const QString &path);

} // namespace ReleaseFormat

} // namespace surr
