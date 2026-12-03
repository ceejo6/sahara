# Sahara

Sahara is a minimal, zero-shell `glibc`-compatible container runtime substrate built on `FROM scratch` for `linux/amd64`. A multi-stage builder on `debian:bookworm-slim` resolves and copies required shared libraries—including `glibc`, dynamic loader (`ld-linux-x86-64.so.2`), OpenSSL runtime libraries, and Name Service Switch (`nsswitch`) modules—alongside CA certificates, timezone data, and a non-root `10001:10001` user identity.

Because Sahara ships no shell, package manager, or interactive utilities, it reduces the runtime footprint (~3.8 MB) and attack surface for compiled native binaries.

## Runtime Contract

- **Base & Architecture:** `FROM scratch` (`linux/amd64`) populated from `debian:bookworm-slim`
- **Execution User:** `10001:10001` (non-root)
- **Shell & Package Manager:** None (`/bin/sh`, `apt`, and `dpkg` are omitted)
- **Name Resolution:** `/etc/nsswitch.conf` configured for `hosts: files dns`
- **TLS Trust Store:** `/etc/ssl/certs/ca-certificates.crt` (`SSL_CERT_FILE=/etc/ssl/certs/ca-certificates.crt`)
- **Timezone Data:** `/usr/share/zoneinfo`

## Using Sahara in Downstream Projects

### 1. Pin a Release Tag in Production

Prefer a pinned version tag (such as `0.1.0`) over `:latest` in production builds so runtime library updates remain reproducible:

```dockerfile
FROM debian:bookworm-slim AS builder

RUN apt-get update \
    && apt-get install -y --no-install-recommends ca-certificates gcc libc6-dev libssl-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY app.c .
RUN gcc -O2 -Wall -Wextra -o /out/app app.c -lssl -lcrypto

FROM ghcr.io/ceejo6/sahara:0.1.0

COPY --chown=10001:10001 --from=builder /out/app /app
USER 10001:10001
ENTRYPOINT ["/app"]
```


