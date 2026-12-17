#!/usr/bin/env python3
"""Create the complete Browser360 release assets for the anonymous Xbox updater.

The Xbox installer is a separate XEX. This script refuses to publish a package
without it, and it never reads credentials or talks to GitHub.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import zipfile


PRODUCT = "browser360-xbox360"
ROOT = "Browser360/"
MAX_PACKAGE = 256 * 1024 * 1024
MAX_UNPACKED = 512 * 1024 * 1024
REQUIRED = ("default.xex", "Browser360-Engine.xex", "Browser360-Updater.xex", "blocklist.txt")
VERSION = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+(?:-(?:dev|rc)\.[0-9]+)?\Z")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def managed_files(source: Path) -> list[tuple[str, Path]]:
    files = [(name, source / name) for name in REQUIRED]
    files.extend((item.relative_to(source).as_posix(), item)
                 for item in sorted((source / "resources").rglob("*")) if item.is_file())
    if not (source / "resources").is_dir() or not any(name.startswith("resources/") for name, _ in files):
        raise ValueError("resources/ is missing or empty")
    seen = set()
    for name, path in files:
        if not path.is_file() or path.is_symlink():
            raise ValueError(f"missing or linked app file: {name}")
        if name.startswith("/") or "\\" in name or any(part in ("", ".", "..") for part in name.split("/")):
            raise ValueError(f"unsafe app path: {name}")
        if name.lower() in seen:
            raise ValueError(f"duplicate app path: {name}")
        seen.add(name.lower())
    for name, path in files:
        if name.endswith(".xex") and path.open("rb").read(4) != b"XEX2":
            raise ValueError(f"invalid XEX header: {name}")
    return sorted(files)


def package(source: Path, version: str, output: Path) -> tuple[Path, Path]:
    if not VERSION.fullmatch(version):
        raise ValueError("version must be numeric semantic version, optionally -dev.N or -rc.N")
    files = managed_files(source)
    unpacked = sum(path.stat().st_size for _, path in files)
    if unpacked > MAX_UNPACKED:
        raise ValueError("unpacked application exceeds 512 MiB")
    output.mkdir(parents=True, exist_ok=True)
    archive = output / f"Browser360-v{version}-Xbox360.zip"
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6,
                         allowZip64=False) as target:
        for name, path in files:
            info = zipfile.ZipInfo(ROOT + name, (2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            with path.open("rb") as stream, target.open(info, "w", force_zip64=False) as sink:
                for block in iter(lambda: stream.read(1024 * 1024), b""):
                    sink.write(block)
    if archive.stat().st_size > MAX_PACKAGE:
        archive.unlink()
        raise ValueError("update archive exceeds 256 MiB")
    manifest = {
        "format": 1,
        "product": PRODUCT,
        "version": version,
        "archiveRoot": ROOT,
        "package": {"name": archive.name, "size": archive.stat().st_size,
                    "sha256": sha256(archive)},
        "unpackedSize": unpacked,
        "files": [{"path": name, "size": path.stat().st_size, "sha256": sha256(path)}
                  for name, path in files],
    }
    metadata = output / "Browser360-Update.json"
    metadata.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    return archive, metadata


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--version", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    archive, metadata = package(args.source, args.version, args.output)
    print(archive)
    print(metadata)


if __name__ == "__main__":
    main()
