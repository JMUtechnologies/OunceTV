#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Compile this checkout locally. Only the output NRO is copied back.
set -eu
cd "$(dirname "$0")"
if [ -z "${OUNCETV_BUILD_IMAGE:-}" ]; then
    devkit=707bcc9f2ce4042bd34eff03b6d3f7eb2670aa2b
    docker build -t ouncetv-devkit:base "https://github.com/ouncebrew/ounce-devkit.git#$devkit"
    docker build --build-arg DEVKIT_IMAGE=ouncetv-devkit:base -t ouncetv-devkit:ffmpeg ffmpeg
    docker build --build-arg DEVKIT_IMAGE=ouncetv-devkit:ffmpeg -t ouncetv-devkit:player smb
    OUNCETV_BUILD_IMAGE=ouncetv-devkit:player
fi
mkdir -p build/package
docker run --rm --network none -v "$PWD:/src:ro" -v "$PWD/build/package:/out" \
    -w /build/kaivideo "$OUNCETV_BUILD_IMAGE" sh -ec '
        cp -R /src/Makefile /src/icon.jpg /src/source /src/data /src/third_party .
        make -j4
        test -s OunceTV.nro
        cp OunceTV.nro /out/
    '
cp build/package/OunceTV.nro ./OunceTV.nro
echo "Built $PWD/OunceTV.nro"
