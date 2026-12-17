#!/usr/bin/env python3
"""Create a bounded, self-checking Xbox update bundle and release metadata.

The launcher default.xex stays installed. This package replaces the menu,
browser engine, updater helper, blocklist, and resources. No credentials or
GitHub access are needed to make the assets.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct


PRODUCT = "browser360-xbox360"
MAGIC = b"B360UPD1"
MAX_PACKAGE = 256 * 1024 * 1024
MAX_UNPACKED = 512 * 1024 * 1024
REQUIRED = ("system/Browser360-Menu.xex", "system/Browser360-Engine.xex", "system/Browser360-Updater.xex", "blocklist.txt")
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
        if ".." in name or len(name.encode("ascii")) > 200 or not re.fullmatch(r"[A-Za-z0-9_./-]+", name):
            raise ValueError(f"unsupported Xbox update path: {name}")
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
    if len(files) > 160 or len(version) >= 48:
        raise ValueError("update bundle exceeds Xbox manifest limits")
    unpacked = sum(path.stat().st_size for _, path in files)
    if unpacked > MAX_UNPACKED:
        raise ValueError("unpacked application exceeds 512 MiB")
    output.mkdir(parents=True, exist_ok=True)
    archive = output / f"Browser360-v{version}-Xbox360.b360"
    with archive.open("wb") as target:
        target.write(MAGIC)
        target.write(struct.pack("<BH", len(version), len(files)))
        target.write(version.encode("ascii"))
        for name, path in files:
            encoded = name.encode("ascii")
            if len(encoded) > 200 or path.stat().st_size > 0xFFFFFFFF:
                raise ValueError(f"update file exceeds format limit: {name}")
            target.write(struct.pack("<HI", len(encoded), path.stat().st_size))
            target.write(bytes.fromhex(sha256(path)))
            target.write(encoded)
            with path.open("rb") as stream:
                for block in iter(lambda: stream.read(1024 * 1024), b""):
                    target.write(block)
    if archive.stat().st_size > MAX_PACKAGE:
        archive.unlink()
        raise ValueError("update archive exceeds 256 MiB")
    manifest = {
        "format": 1,
        "product": PRODUCT,
        "version": version,
        "archiveFormat": "B360UPD1",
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
