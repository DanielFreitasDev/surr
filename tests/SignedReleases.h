#pragma once

#include "MockHttp.h"
#include "ReleaseManifest.h"
#include "UpdateChecker.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTemporaryDir>

/// Um programa até o fim, com prazo; devolve o código de saída (-1 se não saiu).
inline int run(const QString &program, const QStringList &args, QByteArray *out = nullptr,
               const QProcessEnvironment &env = QProcessEnvironment::systemEnvironment())
{
    QProcess p;
    p.setProcessEnvironment(env);
    p.start(program, args);
    if (!p.waitForFinished(60'000)) {
        p.kill();
        return -1;
    }
    if (out) {
        *out = p.readAllStandardOutput();
    }
    return p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
}

inline QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

/// Uma release publicada no servidor falso: manifesto, assinatura e .deb.
struct Release {
    QString version;        ///< do aplicativo
    QString packageVersion; ///< Debian
    QByteArray manifest;
    QByteArray signature;
    QByteArray deb;
};

/**
 * Releases assinadas de verdade (gpg e gpgv com chaves descartáveis), no
 * desenho de endereços das releases do GitHub, para o MockHttp servir. Usado
 * pelo `updatechecker` e pelo `updatemanager`.
 */
class SignedReleases
{
public:
    /// O que falta nesta máquina para montar as releases (vazio: nada).
    static QString missingTools()
    {
        for (const char *tool : {"gpg", "gpgv", "dpkg-deb"}) {
            if (QStandardPaths::findExecutable(QString::fromLatin1(tool)).isEmpty()) {
                return QString::fromLatin1(tool);
            }
        }
        return {};
    }

    /// Gera a chave confiável, uma outra e o chaveiro com as duas.
    bool setUp()
    {
        if (!keys.isValid()) {
            return false;
        }
        QFile::setPermissions(keys.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("GNUPGHOME"), keys.path());
        auto generate = [this](const QString &uid) {
            run(QStringLiteral("gpg"),
                {QStringLiteral("--batch"), QStringLiteral("--pinentry-mode"), QStringLiteral("loopback"),
                 QStringLiteral("--passphrase"), QString(), QStringLiteral("--quick-gen-key"), uid, QStringLiteral("ed25519"),
                 QStringLiteral("sign"), QStringLiteral("never")},
                nullptr, env);
            QByteArray listing;
            run(QStringLiteral("gpg"), {QStringLiteral("--batch"), QStringLiteral("--with-colons"), QStringLiteral("--list-keys"), uid},
                &listing, env);
            for (const QByteArray &line : listing.split('\n')) {
                if (line.startsWith("fpr:")) {
                    return QString::fromLatin1(line.split(':').value(9));
                }
            }
            return QString();
        };
        trusted = generate(QStringLiteral("Chave do surr (teste) <surr@example.invalid>"));
        other = generate(QStringLiteral("Outra chave (teste) <outra@example.invalid>"));
        if (trusted.isEmpty() || other.isEmpty()) {
            return false;
        }
        keyring = keys.filePath(QStringLiteral("chaveiro.gpg"));
        return run(QStringLiteral("gpg"),
                   {QStringLiteral("--batch"), QStringLiteral("--output"), keyring, QStringLiteral("--export"), trusted, other},
                   nullptr, env)
            == 0;
    }

    void tearDown() { run(QStringLiteral("gpgconf"), {QStringLiteral("--kill"), QStringLiteral("gpg-agent")}, nullptr, env); }

    QByteArray sign(const QByteArray &data, const QString &fingerprint)
    {
        const QString in = keys.filePath(QStringLiteral("assinar.json"));
        {
            QFile f(in);
            if (!f.open(QIODevice::WriteOnly)) {
                return {};
            }
            f.write(data);
        }
        QFile::remove(in + QStringLiteral(".sig"));
        run(QStringLiteral("gpg"),
            {QStringLiteral("--batch"), QStringLiteral("--yes"), QStringLiteral("--pinentry-mode"), QStringLiteral("loopback"),
             QStringLiteral("--passphrase"), QString(), QStringLiteral("--local-user"), fingerprint, QStringLiteral("--output"),
             in + QStringLiteral(".sig"), QStringLiteral("--detach-sign"), in},
            nullptr, env);
        return readFile(in + QStringLiteral(".sig"));
    }

    /// Um .deb mínimo da versão, o manifesto do manifesto.sh e a assinatura da
    /// chave confiável.
    Release make(const QString &packageVersion)
    {
        Release r;
        r.packageVersion = packageVersion;
        r.version = surr::ReleaseFormat::upstreamVersion(packageVersion);
        const QString root = keys.filePath(QStringLiteral("raiz-") + packageVersion);
        QDir().mkpath(root + QStringLiteral("/DEBIAN"));
        QFile control(root + QStringLiteral("/DEBIAN/control"));
        if (!control.open(QIODevice::WriteOnly)) {
            return r;
        }
        control.write(QStringLiteral("Package: surr\nVersion: %1\nArchitecture: amd64\nMaintainer: Teste <teste@example.invalid>\n"
                                     "Description: pacote de teste\n")
                          .arg(packageVersion)
                          .toUtf8());
        control.close();
        const QString deb = keys.filePath(QStringLiteral("surr_%1_amd64.deb").arg(packageVersion));
        run(QStringLiteral("dpkg-deb"), {QStringLiteral("--root-owner-group"), QStringLiteral("--build"), root, deb});
        r.deb = readFile(deb);
        run(QStringLiteral("bash"), {QStringLiteral(SURR_SOURCE_DIR "/tools/atualizacao/manifesto.sh"), deb}, &r.manifest);
        r.signature = sign(r.manifest, trusted);
        return r;
    }

    static void publish(MockHttp &http, const Release &r, bool asLatest)
    {
        const QByteArray base = "/releases/download/v" + r.version.toUtf8() + '/';
        http.routes[base + "surr-atualizacao.json"] = {{200, r.manifest}};
        http.routes[base + "surr-atualizacao.json.sig"] = {{200, r.signature}};
        http.routes[base + "surr_" + r.packageVersion.toUtf8() + "_amd64.deb"] = {{200, r.deb}};
        if (asLatest) {
            http.routes["/releases/latest/download/surr-atualizacao.json"] = {{200, r.manifest}};
        }
    }

    surr::UpdateSource source(const MockHttp &http) const
    {
        surr::UpdateSource s;
        s.releasesUrl = QUrl(http.base(QStringLiteral("/releases")));
        s.allowedHosts = {QStringLiteral("127.0.0.1")};
        s.keyring = keyring;
        s.trustedFingerprints = {trusted};
        s.gpgv = QStandardPaths::findExecutable(QStringLiteral("gpgv"));
        s.allowLoopbackHttp = true;
        s.timeoutMs = 5'000;
        return s;
    }

    QTemporaryDir keys;
    QProcessEnvironment env;
    QString keyring;
    QString trusted;
    QString other;
};
