# Sahara

Sahara is a minimal, zero-shell `glibc`-compatible container runtime substrate built on `FROM scratch`. A multi-stage builder on `debian:bookworm-slim` uses `ldd` to resolve and copy required shared libraries—including `glibc`, OpenSSL runtime libraries, and Name Service Switch (`nsswitch`) modules—alongside CA certificates, timezone data, and a non-root `10001:10001` user identity.

Because Sahara ships no shell, package manager, or interactive utilities, it reduces attack surface and runtime footprint for compiled native binaries.

## Runtime Contract

- **Base Image:** `FROM scratch` populated with `ldd`-resolved libraries from `debian:bookworm-slim`
- **Execution User:** `10001:10001` (non-root)
- **Shell & Package Manager:** None (`/bin/sh` and `apt`/`dpkg` are omitted)
- **Name Resolution:** `/etc/nsswitch.conf` configured for `hosts: files dns`
- **TLS Trust Store:** `/etc/ssl/certs/ca-certificates.crt`
- **Timezone Data:** `/usr/share/zoneinfo`

## Using Sahara in Downstream Projects

### 1. Pin a Release Tag in Production

Prefer a versioned tag (such as `0.1.0`) over `:latest` in production `Dockerfile` builds so runtime library updates remain reproducible:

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

