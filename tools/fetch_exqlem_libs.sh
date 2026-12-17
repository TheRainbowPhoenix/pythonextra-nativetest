#!/usr/bin/env bash
# Run on Ubuntu 24.04 amd64, using the configured authenticated apt archive.
set -euo pipefail
out=${1:-build/exqlem-runtime}
mkdir -p "$out"
cd "$out"
apt-get download libjpeg-turbo8 libslirp0
sha256sum ./*.deb > SHA256SUMS
for package in ./*.deb; do
    dpkg-deb -x "$package" .
done
