#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${OXDK_DIR:?Set OXDK_DIR to the OXDK checkout}"
: "${OXDK_LLVM:?Set OXDK_LLVM to the patched Xenon LLVM directory}"
: "${XDK_DIR:?Set XDK_DIR to the installed Xbox SDK}"
export BROWSER360_OXDK=${BROWSER360_OXDK:-$OXDK_DIR}
export BROWSER360_LLVM=${BROWSER360_LLVM:-$OXDK_LLVM}
: "${BROWSER360_LLC:?Set BROWSER360_LLC to the patched Xenon backend llc}"
version=$(python3 - <<'PY'
from pathlib import Path
import re
match = re.search(r'#define B360_VERSION "([^"]+)"', Path('menu/report.h').read_text())
assert match
print(match.group(1))
PY
)
compiler=${B360_CLANG:-"$PWD/menu/xbox360-clang"}
for target in updater menu; do
    make -C "$target" -j4 OXDK_DIR="$OXDK_DIR" OXDK_LLVM="$OXDK_LLVM" CLANG="$compiler"
done
cp updater/default.xex Browser360-Updater.xex
cp menu/default.xex Browser360-Menu.xex
stage="$PWD/build/onefile-stage"
output="$PWD/build/onefile-release"
mkdir -p "$stage/system"
cp Browser360-Menu.xex Browser360-Engine.xex Browser360-Updater.xex "$stage/system/"
cp blocklist.txt "$stage/"
cp -a resources "$stage/"
python3 scripts/embed_bootstrap.py --source "$stage" --version "$version" --output "$output"
make -C boot -j4 OXDK_DIR="$OXDK_DIR" OXDK_LLVM="$OXDK_LLVM" CLANG="$compiler"
cp boot/default.xex default.xex
echo "Single-file bootstrap: $PWD/default.xex"
echo "GitHub update bundle: $output/Browser360-v$version-Xbox360.b360"
