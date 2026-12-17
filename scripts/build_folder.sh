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
for target in menu updater; do
    make -C "$target" -j4 OXDK_DIR="$OXDK_DIR" OXDK_LLVM="$OXDK_LLVM" CLANG="$compiler"
done
app="$PWD/build/folder-stage/Browser360"
output="$PWD/build/folder-release"
mkdir -p "$app/system" "$output"
cp menu/default.xex "$app/default.xex"
cp updater/default.xex "$app/system/Browser360-Updater.xex"
cp Browser360-Engine.xex "$app/system/Browser360-Engine.xex"
cp blocklist.txt "$app/"
cp -a resources "$app/"
python3 scripts/package_update.py --source "$app" --version "$version" --output "$output"
python3 - "$app" "$output" "$version" <<'PY'
from pathlib import Path
import sys
from zipfile import ZipFile, ZIP_DEFLATED

app, output, version = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3]
archive = output / f'Browser360-v{version}-Xbox360.zip'
with ZipFile(archive, 'w', ZIP_DEFLATED) as result:
    for item in sorted(app.rglob('*')):
        if item.is_file():
            result.write(item, item.relative_to(app.parent))
print('Xbox install folder:', app)
print('ZIP for USB:', archive)
PY
