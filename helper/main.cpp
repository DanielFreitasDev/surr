// surr-update-helper — o ajudante root da atualização do surr (0.9).
//
//   pkexec surr-update-helper apply --source <pasta> --from <versão> --to <versão>
//   surr-update-helper recover        (a unidade de boot; também como root)
//
// Instala só o que a chave do projeto assinou, num passo de cada vez, e volta
// à versão anterior em qualquer falha. Desenho: docs/plano/0.9-ATUALIZACAO.md.

#include "HelperSystem.h"
#include "Transaction.h"
#include "surr_config.h"

#include <QCoreApplication>

#include <csignal>
#include <cstdio>

#include <sys/stat.h>
#include <unistd.h>

using namespace surr::helper;

namespace {

int usage()
{
    std::fprintf(stderr,
                 "uso: surr-update-helper apply --source <pasta> --from <versão> --to <versão>\n"
                 "     surr-update-helper recover\n");
    return ExitUsage;
}

} // namespace

int main(int argc, char **argv)
{
    // Se o supervisor cair no meio, o ajudante precisa terminar a volta, e não
    // morrer na próxima escrita no stdout (SIGPIPE) nem com o fim da sessão.
    std::signal(SIGPIPE, SIG_IGN);
    std::signal(SIGHUP, SIG_IGN);
    ::umask(022);

    QCoreApplication app(argc, argv);
    const QStringList args = QCoreApplication::arguments();
    if (::geteuid() != 0) {
        std::fprintf(stderr, "surr-update-helper: precisa rodar como root (pelo pkexec)\n");
        return ExitNotRoot;
    }

    Config config;
    config.stateDir = QStringLiteral("/var/lib/surr/atualizacao");
    config.keyring = QStringLiteral(SURR_UPDATE_KEYRING_INSTALLED);
    config.trustedFingerprints = QStringLiteral(SURR_UPDATE_KEY_FINGERPRINTS).split(QLatin1Char(','));
    ProcessSystem system;
    StdioChannel channel;
    Transaction transaction(config, system, channel);

    if (args.size() == 2 && args.at(1) == QLatin1String("recover")) {
        return transaction.recover();
    }
    if (args.size() == 8 && args.at(1) == QLatin1String("apply") && args.at(2) == QLatin1String("--source")
        && args.at(4) == QLatin1String("--from") && args.at(6) == QLatin1String("--to")) {
        // O pkexec diz quem pediu; os arquivos têm de ser dessa pessoa.
        bool ok = false;
        const uint owner = qEnvironmentVariable("PKEXEC_UID").toUInt(&ok);
        if (!ok) {
            std::fprintf(stderr, "surr-update-helper: sem PKEXEC_UID; rode pelo pkexec\n");
            return ExitUsage;
        }
        ApplyRequest request;
        request.sourceDir = args.at(3);
        request.from = args.at(5);
        request.to = args.at(7);
        request.owner = uid_t(owner);
        return transaction.apply(request);
    }
    return usage();
}
