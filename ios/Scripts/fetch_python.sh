#!/bin/sh
# The Python runtime the app embeds: python.org's iOS XCframework, pinned by version and SHA-256, into ios/Vendor
# (ignored by git). Run once before building.
set -eu
VERSION=3.15.3
SHA256=0b397be1701f9a82169a0105fb726ec094b42cf0c8e8e53a0a23eb459481278e
NAME=python-$VERSION-iOS-XCframework.tar.gz
cd "$(dirname "$0")/.."
mkdir -p Vendor
[ -f "Vendor/$NAME" ] || curl -fL -o "Vendor/$NAME" "https://www.python.org/ftp/python/$VERSION/$NAME"
echo "$SHA256  Vendor/$NAME" | shasum -a 256 -c -
rm -rf Vendor/py
mkdir Vendor/py
tar -xzf "Vendor/$NAME" -C Vendor/py
