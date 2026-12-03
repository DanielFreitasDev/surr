// surr-update-helper-e2e — a mesma transação do ajudante root, para a prova de
// ponta a ponta em contêiner (tools/atualizacao/e2e-ajudante.sh). Só existe no
// build de teste e nunca é instalado: o ajudante de verdade (helper/main.cpp)
// tem a chave, a pasta e os caminhos fixos no binário, sem opção para trocar.
//
//   surr-update-helper-e2e apply   --state <pasta> --keyring <arquivo> --fingerprint <fpr>
//                                  --source <pasta> --from <versão> --to <versão> [--crash-at <etapa>]
//   surr-update-helper-e2e recover --state <pasta> --keyring <arquivo> --fingerprint <fpr>

#include "HelperSystem.h"
#include "Transaction.h"

#include <QCoreApplication>
#include <QHash>

#include <csignal>
#include <cstdio>

#include <sys/stat.h>
#include <unistd.h>

using namespace surr::helper;

int main(int argc, char **argv)
{
    std::signal(SIGPIPE, SIG_IGN);
    std::signal(SIGHUP, SIG_IGN);
    ::umask(022);
    QCoreApplication app(argc, argv);
    const QStringList args = QCoreApplication::arguments();
    if (args.size() < 2 || args.size() % 2 != 0) {
        std::fprintf(stderr, "uso: veja o comentário no topo do arquivo\n");
        return ExitUsage;
    }
    QHash<QString, QString> options;
    for (int i = 2; i + 1 < args.size(); i += 2) {
        options.insert(args.at(i), args.at(i + 1));
    }

    Config config;
    config.stateDir = options.value(QStringLiteral("--state"));
    config.keyring = options.value(QStringLiteral("--keyring"));
    config.trustedFingerprints = {options.value(QStringLiteral("--fingerprint"))};
    config.commandTimeoutMs = 60 * 1000;
    ProcessSystem system;
    StdioChannel channel;
    Transaction transaction(config, system, channel);
    transaction.setCrashPointForTesting(options.value(QStringLiteral("--crash-at")));

    if (args.at(1) == QLatin1String("recover")) {
        return transaction.recover();
    }
    if (args.at(1) == QLatin1String("apply")) {
        bool ok = false;
        const uint owner = qEnvironmentVariable("PKEXEC_UID").toUInt(&ok);
        if (!ok) {
            std::fprintf(stderr, "sem PKEXEC_UID\n");
            return ExitUsage;
        }
        ApplyRequest request;
        request.sourceDir = options.value(QStringLiteral("--source"));
        request.from = options.value(QStringLiteral("--from"));
        request.to = options.value(QStringLiteral("--to"));
        request.owner = uid_t(owner);
        return transaction.apply(request);
    }
    return ExitUsage;
}
