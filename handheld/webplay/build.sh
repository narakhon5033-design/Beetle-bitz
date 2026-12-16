#!/usr/bin/env bash
# Builds the phone/browser version: the handheld core compiled to WebAssembly,
# embedded in one HTML file. Needs clang, lld and wasi-libc
# (Ubuntu: apt install clang lld wasi-libc).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
out="${1:-$here/../../web/handheld/play/index.html}"
tmp="$(mktemp -d)"
clang++ --target=wasm32-wasi --sysroot=/usr -isystem /usr/include/wasm32-wasi -mexec-model=reactor \
  -O2 -std=c++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -nostdlib++ \
  -I"$here/../src/core" "$here"/../src/core/*.cpp "$here/web.cpp" -o "$tmp/bb.wasm" \
  -L/usr/lib/wasm32-wasi -lc -Wl,--allow-undefined
mkdir -p "$(dirname "$out")"
python3 - "$here/template.html" "$tmp/bb.wasm" "$out" <<'PY'
import base64, sys
t = open(sys.argv[1]).read()
w = base64.b64encode(open(sys.argv[2], 'rb').read()).decode()
open(sys.argv[3], 'w').write(t.replace('__WASM__', w))
PY
echo "wrote $out"
