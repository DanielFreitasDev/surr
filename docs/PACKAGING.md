# Kubuntu package

The published binary targets Kubuntu 26.04 LTS on amd64 with KDE Plasma 6 on
Wayland. The package installs the application in `/usr/bin/surr`, the engine in
KDE's `libexec` and the data in `/usr/share/surr`. The launcher uses the
executable's absolute path so the portal recognizes the same app-id as the
manual installation. The installation and migration instructions are in the
[README](../README.md).

## Build locally

Use a checkout with the submodules initialized, or extract the release's
`surr-<package version>-fonte.tar.xz` file. At the root of the source, run the
commands below on a development Kubuntu 26.04.

```bash
sudo apt update
sudo apt install build-essential dpkg-dev fakeroot
sudo apt build-dep ./
dpkg-buildpackage -b -us -uc
```

The `.deb` lands in the folder above the source. debhelper runs the tests and
uses `dpkg-shlibdeps` to compute the dependencies of the libraries linked into
the binaries. The QML modules, the SQLite driver, KWallet and the portals are
loaded at run time and are declared in [debian/control](../debian/control).

The first package is `0.2.1-1`. The number after the hyphen is the packaging
revision. A distribution-only fix increments that revision in
`debian/changelog`. When the application version changes, also update the
version in that file and restart the revision at `1`.

## Validate and publish

The **Kubuntu package** workflow builds the source archive that will be
distributed, including the transcribe.cpp submodule. On another clean Ubuntu
26.04 image, it installs the binary with `apt-get install --no-install-recommends`.
The test checks the launcher's `Exec`, compares the application's version with
the package's and makes the engine tell speech from silence using the installed
data. `surr-snapshot` renders the settings pages and the capsule states with
those dependencies. Finally, the workflow tests removal through APT.
[Package test](../debian/tests/installation) · [Workflow](../.github/workflows/deb-package.yml)

Publishing a new release with the tag `v<application version>` triggers that
flow and attaches the `.deb`, the full source, `SHA256SUMS`, the update manifest
`surr-atualizacao.json` and the signatures `SHA256SUMS.sig` and
`surr-atualizacao.json.sig`, after validation. Since 0.9.2, the release goes out
as a **pre-release**, and the flow itself promotes it to newest at the end:

```bash
gh release create v<version> --prerelease --target <merge commit> \
    --title "surr <version>" --notes-file <notes>
```

The pre-release stays out of `releases/latest`, the address that installed surrs
query: none of them sees the new version before the package, the manifest and
the signatures. The flow's last step (`gh release edit
--prerelease=false --latest`) makes it the newest; the address
`releases/latest/download/…` starts serving it about 2 min after the API
(GitHub's cache, measured in 0.9.2) and, until then, serves the previous one,
whole and signed. If the flow fails before that, the release stays a
pre-release and the installations stay on the previous version, with no error;
the fix (running it again, or deleting the pre-release and the tag and
publishing another) is not urgent. If only the promotion fails, run the same
`gh release edit v<version> --prerelease=false --latest`.

Up to 0.9.1, the release went out published directly, and `releases/latest`
pointed to it 15 to 17 min before the files. Anyone looking for versions in that
interval got a 404: the App page showed "The check did not work", with "The
newest version has not finished being published yet.", and the next check came
2 h later. Published without `--prerelease`, the release still goes through
that, and the flow warns right at the start.

Before publishing, rehearse on the version's branch, with the version commit
already in:

```bash
gh workflow run deb-package.yml --ref <branch>
```

It is the same build, the same suite and the same install test on the clean
Ubuntu, without publishing anything; only the steps that attach and promote the
release are left out. In 0.3.0, the install test caught a freeze only after the
release was already published, and the version was left without a package. In
0.4.0, the rehearsal passed before the merge, and the release went out the first
time.
Since 0.9, a packaging-only fix goes out as a **new release** (the application's
next version), and not as a revision swapped inside a published release. The
update through surr itself needs the installed version's signed manifest to
guarantee the way back; swapping a release's `.deb` would leave whoever has the
previous revision without that manifest, and the update would be refused before
it starts. The workflow on `main` (**Actions → Kubuntu package → Run workflow**)
still serves as a rehearsal: it builds and checks everything, but the artifact
comes out without the signatures, which only the release makes.

To check a download, save the `.deb` and `SHA256SUMS` in the same folder. The
second command checks the attestation signed by GitHub Actions and shows which
commit generated the file.

```bash
sha256sum --check --ignore-missing SHA256SUMS
gh attestation verify surr_0.9.2-1_amd64.deb --repo DanielFreitasDev/surr
```

## Release signing (0.9)

The update through surr itself only installs what the project's key signed
(design in [ARCHITECTURE](ARCHITECTURE.md), "The update is a transaction").

- **The key.** OpenPGP ed25519, signing only, no expiry, fingerprint
  `5049 8349 6D58 A082 17F4  F005 8CA2 513B B2E4 2AC9`. The public part lives in
  `data/keys/updates.gpg`, ships in the package in `/usr/share/surr/keys/`, and
  the fingerprint is pinned in the binary through `data/keys/updates.fpr` (read
  by `cmake/SurrUpdate.cmake`). The `update` check of `verify.sh` checks that
  the two name the same key.
- **Where the private one lives.** In the secret `SURR_CHAVE_ASSINATURA` of the
  GitHub environment `assinatura`, whose deployment policy only accepts `v*`
  tags, and in a backup copy of the maintainer's, off the computer. Only the
  `publish` job declares the environment; a workflow running on a branch does
  not read the secret.
- **What the workflow does.** `package` generates the manifest with
  `tools/update/manifest.sh` (it goes into `SHA256SUMS` and the attestation) and
  rehearses the signing with a disposable key, on every run. `publish` imports
  the key from the secret and signs through `tools/update/sign.sh`, which checks
  each signature against the keyring and the repository's fingerprint: with
  another key in the secret, the release stops before attaching any file.
- **Check by hand** (the same check surr does):

  ```bash
  gpgv --keyring ./data/keys/updates.gpg SHA256SUMS.sig SHA256SUMS
  gpgv --keyring ./data/keys/updates.gpg surr-atualizacao.json.sig surr-atualizacao.json
  ```

- **Rotating the key** (if the private one leaks or is lost). Generate the new
  one; publish a release, signed by the old key, whose package carries both keys
  in `data/keys/updates.gpg` and both fingerprints in `updates.fpr` (the signing
  one first); only in the following releases sign with the new one and, when no
  one is left on the old versions, drop the old one. If the private one is lost
  with no copy, whoever has surr installed has to install a version with the new
  key by hand. If it leaks, publish the revocation
  (`certificado-de-revogacao.rev` from the backup copy) and do the rotation
  anyway.
- **Prove the root helper** without touching this machine's system:
  `tools/update/e2e-helper.sh` (disposable Ubuntu 26.04 in Docker, real apt and
  dpkg, 16 scenarios with fake packages and a disposable key).
- **Accepted risks** (clean-context review of 2026-12-03):
  - whoever can create a `v*` tag in the repository (the maintainer, or a leaked
    token of theirs) runs that tag's workflow with the secret and can take the
    key. It is the price of the key on GitHub Actions. The tag rule "Tags de
    versão" (a repository ruleset, since 2026-12-03) narrows the reach: only the
    administrator role creates, moves or deletes `v*`, and a published tag does
    not change;
  - the helper accepts any signed version higher than the installed one, not
    only the newest: with the password still remembered by polkit (5 minutes), a
    process in the session could install an intermediate version;
  - the recovery that the supervisor calls at once, if the helper dies, may ask
    for the password again; if refused, the rollback is left for the next boot;
  - the boot recovers with whatever helper is installed, which may be the new
    version's; the rollback does not depend on its key (the previous `.deb`'s sum
    goes into the journal at the check), but it depends on it running.
