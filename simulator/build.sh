#!/usr/bin/env bash
# Builds the Simulator into simulator/build:
#   simulator/build.sh
# Builds it and serves it on this computer until Ctrl+C, at port 6931 or another:
#   simulator/build.sh serve [port]
set -euo pipefail

if (($# > 2)) || [[ ${1:-serve} != serve || ! ${2:-6931} =~ ^[0-9]+$ ]]; then
  echo "Usage: $0 [serve [port]]" >&2
  exit 2
fi

cd "$(dirname "${BASH_SOURCE[0]}")"
# Where the Arch Linux package puts it. A new shell may not have it in its PATH.
PATH=$PATH:/usr/lib/emscripten
required=$(<EMSCRIPTEN_VERSION)

if ! command -v emcc >/dev/null; then
  echo "The Simulator needs the Emscripten compiler, version $required, but" \
    "emcc was not found. See https://emscripten.org/docs/getting_started/downloads.html" >&2
  exit 1
fi
# Packages that are built from source add "-git".
installed=$(emcc -dumpversion)
if [[ ${installed%-git} != "$required" ]]; then
  echo "The Simulator needs version $required of the Emscripten compiler, but" \
    "$(command -v emcc) is version $installed. The required version is set in" \
    "simulator/EMSCRIPTEN_VERSION." >&2
  exit 1
fi

rm -rf build
mkdir build
em++ -std=c++17 -O2 -Wall -Wextra -I ../lib/Toy/src \
  src/simulator.cpp ../lib/Toy/src/*.cpp -lembind \
  -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node \
  -o build/simulator.mjs
cp page/* build/
echo "Built the Simulator in $PWD/build"

if [[ ${1:-} == serve ]]; then
  exec python3 serve.py "${2:-6931}"
fi
