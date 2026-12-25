#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
docker run --rm -e ENABLE_SSH="${ENABLE_SSH:-1}" -v "$PWD:/work/DevOpsNX2" -w /work/DevOpsNX2 --entrypoint /bin/bash "${IMAGE:-ounce-devkit}" -ec '
test -f "$DEVKITPRO/libounce/switch2_rules" || { echo "Missing libounce switch2_rules"; exit 1; }
if ! command -v pkg-config >/dev/null; then apt-get update && apt-get install -y pkg-config; fi
export PKG_CONFIG_LIBDIR="$DEVKITPRO/portlibs/switch/lib/pkgconfig"
export PKG_CONFIG_PATH=
if ! pkg-config --exists sdl2 libcurl || ! test -s "$DEVKITPRO/portlibs/switch/lib/libmbedtls.a"; then
  dkp-pacman -Sy --needed --noconfirm switch-sdl2 switch-curl switch-mbedtls
fi
if [ "$ENABLE_SSH" = 1 ]; then
  if ! pkg-config --exists libssh2; then
    dkp-pacman -Sy --needed --noconfirm switch-libssh2
  fi
  pkg-config --exists libssh2 || { echo "libssh2 unavailable: rebuild with ENABLE_SSH=0"; exit 1; }
fi
test -s /etc/ssl/certs/ca-certificates.crt || { echo "Install ca-certificates in the image first"; exit 1; }
mkdir -p romfs
cp /etc/ssl/certs/ca-certificates.crt romfs/ca-bundle.pem
make clean
make -j2 ENABLE_SSH="$ENABLE_SSH"
test -s DevOpsNX2.nro
if ! command -v python3 >/dev/null; then apt-get update && apt-get install -y --no-install-recommends python3; fi
python3 tools/check_nro.py DevOpsNX2.nro
mkdir -p dist/switch/DevOpsNX2
cp DevOpsNX2.nro dist/switch/DevOpsNX2/
'
printf 'NRO: %s/dist/switch/DevOpsNX2/DevOpsNX2.nro\n' "$PWD"
