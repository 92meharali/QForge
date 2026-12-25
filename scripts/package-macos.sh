#!/bin/bash
set -euo pipefail

cd "$(dirname "$0")/.."
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DQSIM_BUILD_UI=ON -DQSIM_BUILD_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure

source_app=build/ui/QForge.app
if [[ -d build/ui/Release/QForge.app ]]; then source_app=build/ui/Release/QForge.app; fi
mkdir -p dist
stage="$(mktemp -d "$PWD/build/package.XXXXXX")"
trap 'rm -rf "$stage"' EXIT
app="$stage/QForge.app"
ditto "$source_app" "$app"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
ditto "$app" dist/QForge.app
codesign --verify --strict dist/QForge.app
ditto -c -k --keepParent dist/QForge.app dist/QForge-macOS.zip
echo "Created dist/QForge.app and dist/QForge-macOS.zip"
