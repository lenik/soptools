ARG BASE_IMAGE=b4f-rockynode:10
FROM ${BASE_IMAGE}

# Entrypoint needs root (postgres init, nginx). Base defaults to USER node.
USER root

LABEL org.opencontainers.image.title="demo"
LABEL org.opencontainers.image.version="1.0"

ENV LANG=zh_CN.UTF-8 \
    LC_ALL=zh_CN.UTF-8 \
    JWT_ACCESS_SECRET=demo-prod-access-secret-change-me \
    JWT_REFRESH_SECRET=demo-prod-refresh-secret-change-me \
    PLAYWRIGHT_BROWSERS_PATH=/opt/ms-playwright

RUN mkdir -p \
      /home/data/project/demo/upload \
      /home/data/project/demo/cache \
      /home/data/project/demo/log/backend \
      /home/data/project/demo/log/web \
      /home/data/project/demo/log/mobile \
      /var/lib/pgsql/data \
      /var/lib/demo/wal \
      /var/lib/demo/base \
      /var/log/nginx \
      /var/log/postgresql \
      /var/run/postgresql \
      /var/www/demo \
      /var/www/mobile \
      /etc/nginx/certs \
      /app \
      /opt/ms-playwright \
    && chown -R postgres:postgres \
      /var/lib/pgsql /var/lib/demo /var/log/postgresql /var/run/postgresql \
    && chown node:node /opt/ms-playwright

# --- deps layer: host-prepared node_modules (cached while lockfile unchanged) ---
COPY app/package.json app/pnpm-lock.yaml /app/
COPY app/node_modules /app/node_modules
COPY e2e /opt/demo-e2e
COPY ms-playwright /opt/ms-playwright
COPY features.env /tmp/demo-features.env
COPY entrypoint.sh /entrypoint.sh
COPY source.d /opt/demo/source.d
COPY nginx/nginx.conf /etc/nginx/nginx.conf
COPY nginx/ /opt/demo/nginx/
COPY demo-pg-backup /usr/local/bin/demo-pg-backup

WORKDIR /app

# Host-copied node_modules keep a host pnpm storeDir; do not `pnpm rebuild`.
# Optional natives (argon2) are verified only when present in the dep graph.
RUN chmod +x /entrypoint.sh /usr/local/bin/demo-pg-backup \
    && chown -R node:node /app /opt/demo-e2e \
    && export PRISMA_CLI_BINARY_TARGETS=rhel-openssl-3.0.x \
    && printf '%s\n' "store-dir=/var/cache/pnpm/store" > /app/.npmrc \
    && chown node:node /app/.npmrc \
    && if [ -f node_modules/argon2/package.json ]; then \
         echo "demo: verify argon2 (prebuilt .node; no pnpm rebuild — host store path mismatch)" \
         && runuser -u node -- env HOME=/home/node \
              bash -lc 'node -e "require(\"argon2\")"'; \
       else \
         echo "demo: argon2 not in image deps (skipped)"; \
       fi \
    && if [ -f /opt/demo-e2e/package.json ]; then \
         dnf install -y --setopt=install_weak_deps=False \
           alsa-lib atk at-spi2-atk cairo cups-libs dbus-libs \
           gtk3 libX11 libXcomposite libXdamage libXext libXfixes \
           libXrandr libxcb libxkbcommon mesa-libgbm nss nspr pango \
           libatomic \
         && dnf clean all \
         && if [ ! -d /opt/demo-e2e/node_modules ]; then \
              echo "demo: ERROR e2e packaged without node_modules — re-run prepare-context -e" >&2; \
              exit 1; \
            fi \
         && if [ -n "$(find /opt/ms-playwright -type f \( -name chrome -o -name chrome-headless-shell -o -name chromium \) 2>/dev/null | head -1)" ]; then \
              echo "demo: Chromium reused from build context (host Playwright cache)"; \
            else \
              echo "demo: Chromium missing in context — downloading inside image build…"; \
              runuser -u node -- env HOME=/home/node \
                PLAYWRIGHT_BROWSERS_PATH=/opt/ms-playwright \
                bash -lc 'cd /opt/demo-e2e && pnpm exec playwright install chromium'; \
            fi \
         && test -f /opt/demo-e2e/node_modules/@playwright/test/package.json \
         && test -n "$(find /opt/ms-playwright -type f \( -name chrome -o -name chrome-headless-shell -o -name chromium \) 2>/dev/null | head -1)"; \
       else \
         echo "demo: e2e module omitted in this image"; \
       fi \
    && test -f node_modules/fastify/package.json

# --- app payload (changes often; does not re-copy node_modules) ---
COPY app/backend /app/backend
COPY app/prisma /app/prisma
COPY app/prisma-generated /app/prisma-generated
COPY web /var/www/demo
COPY mobile-www /var/www/mobile

RUN mkdir -p node_modules/.prisma \
    && rm -rf node_modules/.prisma/client \
    && cp -a prisma-generated node_modules/.prisma/client \
    && for d in node_modules/.pnpm/@prisma+client@*/node_modules; do \
         mkdir -p "$d/.prisma"; \
         rm -rf "$d/.prisma/client"; \
         cp -a prisma-generated "$d/.prisma/client"; \
       done \
    && rm -rf prisma-generated \
    && chown -R node:node /app /opt/demo-e2e /opt/ms-playwright /var/cache/pnpm /opt/minimal \
    && test -f node_modules/.prisma/client/libquery_engine-rhel-openssl-3.0.x.so.node \
    && test -f node_modules/.pnpm/@prisma+client@*/node_modules/.prisma/client/index.js \
    && test -f /app/prisma/schema.prisma \
    && test -f /app/backend/dist/server.js \
    && rm -f /tmp/demo-features.env

ENV PGDATA=/var/lib/pgsql/data/pgdata \
    BACKUP_ROOT=/var/lib/demo \
    PORT=8080 \
    DEMO_DATA_DIR=/home/data/project/demo \
    DEMO_UPLOAD_DIR=/home/data/project/demo/upload \
    DEMO_CACHE_DIR=/home/data/project/demo/cache \
    DEMO_LOG_DIR=/home/data/project/demo/log/backend \
    PNPM_STORE_DIR=/var/cache/pnpm/store \
    PATH=/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

EXPOSE 80 443 8080 8443 8081 5369

VOLUME [ \
  "/home/data/project/demo", \
  "/var/lib/pgsql/data", \
  "/var/lib/demo", \
  "/var/log/nginx", \
  "/var/log/postgresql" \
]

ENTRYPOINT ["/entrypoint.sh"]
CMD ["demo"]
