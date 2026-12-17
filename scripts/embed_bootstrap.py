#!/usr/bin/env python3
"""Generate the one-file bootstrap payload and build-time constants."""
import argparse
import hashlib
import json
from pathlib import Path

from package_update import package


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True,
                        help="staging folder with system/*.xex, resources, blocklist.txt")
    parser.add_argument("--version", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    bundle, metadata = package(args.source, args.version, args.output)
    boot = Path(__file__).resolve().parents[1] / "boot"
    size = bundle.stat().st_size
    digest = hashlib.sha256(bundle.read_bytes()).hexdigest()
    (boot / "package.h").write_text(
        f'#define B360_BOOT_VERSION "{args.version}"\n'
        f'#define B360_PACKAGE_SIZE {size}U\n'
        f'#define B360_PACKAGE_SHA256 "{digest}"\n', encoding="ascii")
    (boot / "payload.S").write_text(
        '.section .rodata\n.balign 16\n'
        '.globl b360_package_start\nb360_package_start:\n'
        f'.incbin {json.dumps(str(bundle.resolve()))}\n'
        '.globl b360_package_end\nb360_package_end:\n'
        '.balign 4\n', encoding="ascii")
    print(bundle)
    print(metadata)
    print("Build boot/default.xex after the generated payload.S and package.h")


if __name__ == "__main__":
    main()
