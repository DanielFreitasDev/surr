// surr-update-helper-e2e — the same transaction as the root helper, for the
// end-to-end proof in a container (tools/update/e2e-helper.sh). It only exists
// in the test build and is never installed: the real helper (helper/main.cpp)
// has the key, the folder and the paths fixed in the binary, with no option to
// change them.
//
//   surr-update-helper-e2e apply   --state <dir> --keyring <file> --fingerprint <fpr>
//                                  --source <dir> --from <version> --to <version> [--crash-at <step>]
//   surr-update-helper-e2e recover --state <dir> --keyring <file> --fingerprint <fpr>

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
        std::fprintf(stderr, "usage: see the comment at the top of the file\n");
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
            std::fprintf(stderr, "no PKEXEC_UID\n");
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
