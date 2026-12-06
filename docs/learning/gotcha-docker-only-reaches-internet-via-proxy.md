---
name: On this machine the Docker container only reaches the internet through the proxy
description: with no direct way out, the container's apt fails with "Unable to connect to archive.ubuntu.com"; the proxy listens on the host's 127.0.0.1, so it is --network host and the proxy in APT.
type: project
category: gotcha
date: 2026-12-03
---
A container that downloads from the internet here needs the machine's proxy, and
the proxy listens on the host's `127.0.0.1`. Run with `--network host` and pass
the proxy to APT.

**Problem/Context:** on 2026-12-03, `apt-get update` in an `ubuntu:26.04` failed
with `Unable to connect to archive.ubuntu.com:80`. With the workflow's HTTPS
mirror, it gave `Unable to connect to azure.archive.ubuntu.com:443`, with and
without `--network host`. DNS resolved inside the container. The host does not
go out directly either (`curl --noproxy '*'` gave 000); only through the
`https_proxy` proxy (200), the one in ENVIRONMENT-FINDINGS §5. Docker has no proxy
configured (there is no `~/.docker/config.json`).

**Why it matters:** the error looks like the Ubuntu mirror's. The recipe for
reproducing CI in Docker (`gotcha-package-test-without-kde-theme.md`) does not
mention the proxy.

**How to apply:** keep the workflow's recipe (HTTPS mirror and the host's roots
in `/surr-apt-ca.crt`) and add the proxy:

```bash
docker run --rm --init --network host -e APT_PROXY="$https_proxy" \
  -v /etc/ssl/certs/ca-certificates.crt:/surr-apt-ca.crt:ro … ubuntu:26.04 bash script.sh
# in the script, before apt-get update:
printf 'Acquire::http::Proxy "%s";\nAcquire::https::Proxy "%s";\n' "$APT_PROXY" "$APT_PROXY" \
  > /etc/apt/apt.conf.d/86surr-proxy
```

In a `docker build`, the equivalent would be `--network host` with
`--build-arg https_proxy=…` (not tested).

**Evidence:** the three attempts above and the update test that passed with this
recipe (`gotcha-updating-via-deb.md`), on 2026-12-03.
