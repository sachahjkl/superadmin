#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"
mkdir -p build
formula --threads 4 build --cache never --define THREADS_PTHREAD=true \
    --collection "trame=${TRAME:?Enter nix develop first}/src" \
    --collection "vendor=$TRAME/vendor" tools/admintool -o build/admintool
exec ./build/admintool "${@:-build}"
