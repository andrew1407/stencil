#!/bin/sh
# Installs the Zig toolchain the cli builds with into /opt and links it on PATH, its tarball checked
# against the sha256 ziglang.org publishes for it. Shared by the cli, mcp and bot images, and read
# from their build args: ZIG_VERSION, TARGETARCH (BuildKit's amd64/arm64), ZIG_ARCH to force an
# arch, and ZIG_URL with ZIG_SHA256 for another tarball (a ziglang.org/builds/ nightly).
set -eux

arch="${ZIG_ARCH:-}"
if [ -z "$arch" ]; then
  case "${TARGETARCH:-amd64}" in
    amd64) arch=x86_64 ;;
    arm64) arch=aarch64 ;;
    *) echo "unsupported TARGETARCH: ${TARGETARCH}" >&2; exit 1 ;;
  esac
fi

if [ -n "${ZIG_URL:-}" ]; then
  url="$ZIG_URL"
  sum="${ZIG_SHA256:?ZIG_URL needs ZIG_SHA256, the sha256 of that tarball}"
else
  url="https://ziglang.org/download/${ZIG_VERSION}/zig-${arch}-linux-${ZIG_VERSION}.tar.xz"
  case "${ZIG_VERSION}-${arch}" in
    0.17.1-x86_64) sum=3581863e3cbcfd0fce0efc682ce7e9e93da96668a977791d356a26d2a7e9b17a ;;
    0.17.1-aarch64) sum=a1546d5646eb184437918d6635ca6b762a0e889eac09cef720ee7a1ed3fe7795 ;;
    *) sum="${ZIG_SHA256:?no sha256 is pinned for Zig ${ZIG_VERSION} ${arch}: pass ZIG_SHA256}" ;;
  esac
fi

curl -fsSL "$url" -o /tmp/zig.tar.xz
echo "$sum  /tmp/zig.tar.xz" | sha256sum -c -
tar -xJf /tmp/zig.tar.xz -C /opt
rm /tmp/zig.tar.xz
ln -s /opt/zig-*/zig /usr/local/bin/zig
echo "$arch" > /zig-arch
