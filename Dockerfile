# syntax=docker/dockerfile:1.7
# ==============================================================================
# SAHARA: ldd-Curated glibc + TLS Runtime Substrate on scratch
# ==============================================================================
FROM debian:bookworm-slim AS curator

SHELL ["/bin/bash", "-o", "pipefail", "-c"]

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates \
    gcc \
    libc6-dev \
    libssl-dev \
    tzdata \
    && update-ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /work
COPY test/probe.c /work/probe.c

RUN set -e; \
    gcc -O2 -Wall -Wextra /work/probe.c -o /work/probe-bin -lssl -lcrypto && \
    mkdir -p /sahara/rootfs/etc \
      /sahara/rootfs/usr/share/zoneinfo \
      /sahara/rootfs/tmp && \
    ldd /work/probe-bin \
      | awk '{ \
          gsub(/^[[:space:]]+/, "", $1); \
          if ($2 == "=>" && $3 ~ /^\//) print $3; \
          else if ($1 ~ /^\//) print $1; \
        }' \
      | sort -u \
      | while read -r lib_path; do \
          [ -e "$lib_path" ] || continue; \
          dest="/sahara/rootfs${lib_path}"; \
          mkdir -p "$(dirname "$dest")"; \
          cp -L "$lib_path" "$dest"; \
        done && \
    for nss_lib in /lib/x86_64-linux-gnu/libnss_dns.so* /lib/x86_64-linux-gnu/libnss_files.so* /lib/x86_64-linux-gnu/libresolv.so*; do \
      [ -e "$nss_lib" ] || continue; \
      dest="/sahara/rootfs${nss_lib}"; \
      mkdir -p "$(dirname "$dest")"; \
      cp -L "$nss_lib" "$dest"; \
    done && \
    test -e /sahara/rootfs/lib64/ld-linux-x86-64.so.2 && \
    test -e /sahara/rootfs/lib/x86_64-linux-gnu/libc.so.6 && \
    cp -r /etc/ssl /sahara/rootfs/etc/ && \
    cp -r /usr/share/zoneinfo /sahara/rootfs/usr/share/ && \
    printf 'passwd: files\ngroup: files\nhosts: files dns\nnetworks: files\n' > /sahara/rootfs/etc/nsswitch.conf && \
    chmod 0644 /sahara/rootfs/etc/nsswitch.conf && \
    echo "sahara:x:10001:10001:Sahara Runtime:/:/sbin/nologin" > /sahara/rootfs/etc/passwd && \
    echo "sahara:x:10001:" > /sahara/rootfs/etc/group && \
    chmod 0644 /sahara/rootfs/etc/passwd /sahara/rootfs/etc/group && \
    chmod 1777 /sahara/rootfs/tmp

# ==============================================================================
# Stage 2: Pristine Sahara Base (Zero Shell, Zero Package Manager)
# ==============================================================================
FROM scratch

COPY --from=curator /sahara/rootfs/ /

USER 10001:10001
ENV SSL_CERT_FILE=/etc/ssl/certs/ca-certificates.crt