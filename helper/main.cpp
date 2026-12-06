// surr-update-helper: the root helper of the surr update (0.9).
//
//   pkexec surr-update-helper apply --source <folder> --from <version> --to <version>
//   surr-update-helper recover        (the boot unit; also as root)
//
// Installs only what the project key signed, one step at a time, and goes back
// to the previous version on any failure. Design: docs/plan/0.9-UPDATE.md.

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
                 "usage: surr-update-helper apply --source <folder> --from <version> --to <version>\n"
                 "     surr-update-helper recover\n");
    return ExitUsage;
}

} // namespace

int main(int argc, char **argv)
{
    // If the supervisor dies midway, the helper must finish the rollback, and not
    // die on the next write to stdout (SIGPIPE) nor with the end of the session.
    std::signal(SIGPIPE, SIG_IGN);
    std::signal(SIGHUP, SIG_IGN);
    ::umask(022);

    QCoreApplication app(argc, argv);
    const QStringList args = QCoreApplication::arguments();
    if (::geteuid() != 0) {
        std::fprintf(stderr, "surr-update-helper: must run as root (through pkexec)\n");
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
        // pkexec says who asked; the files must belong to that person.
        bool ok = false;
        const uint owner = qEnvironmentVariable("PKEXEC_UID").toUInt(&ok);
        if (!ok) {
            std::fprintf(stderr, "surr-update-helper: no PKEXEC_UID; run it through pkexec\n");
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
