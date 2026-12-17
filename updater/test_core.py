#!/usr/bin/env python3
"""Exercise bundle verification, install, and interrupted update recovery on host."""
from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from package_update import package


def write(path: Path, content: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(content)


def ready(root: Path, version: str, bundle: Path) -> None:
    text = f"B360READY1\n{version}\n{bundle.stat().st_size}\n{hashlib.sha256(bundle.read_bytes()).hexdigest()}\n"
    write(root / "b360-update/ready.txt", text.encode())
    write(root / "b360-update/package.b360", bundle.read_bytes())


def run(exe: Path, action: str, root: Path, success: bool) -> str:
    result = subprocess.run([str(exe), action, str(root) + "/"], capture_output=True, text=True)
    assert (result.returncode == 0) == success, (result.returncode, result.stdout, result.stderr)
    return result.stdout


with tempfile.TemporaryDirectory(prefix="b360-update-test-") as temporary:
    tmp = Path(temporary)
    exe = tmp / "updater-host"
    mbed = ROOT / "menu/vendor/mbedtls"
    subprocess.run(["cc", "-DB360_HOST", '-DMBEDTLS_CONFIG_FILE="mbedtls_config_xbox.h"',
                    "-I" + str(mbed / "include"), "-I" + str(ROOT / "menu/vendor/x360https"),
                    str(ROOT / "updater/core.c"), str(ROOT / "updater/host_main.c"),
                    str(mbed / "library/sha256.c"), str(mbed / "library/platform_util.c"),
                    "-o", str(exe)], check=True)
    source, app = tmp / "source", tmp / "app"
    names = ("system/Browser360-Menu.xex", "system/Browser360-Engine.xex", "system/Browser360-Updater.xex", "blocklist.txt")
    for name in names:
        payload = b"XEX2" + b"n" * 50 if name.endswith(".xex") else b"new blocklist"
        write(source / name, payload)
        write(app / name, b"XEX2" + b"o" * 50 if name.endswith(".xex") else b"old blocklist")
    write(source / "resources/en/test.txt", b"new resource")
    write(app / "resources/en/test.txt", b"old resource")
    bundle, manifest = package(source, "0.1.0-dev.3", tmp)
    assert manifest.is_file()
    ready(app, "0.1.0-dev.3", bundle)
    assert "INSTALLED" in run(exe, "apply", app, True)
    for name in (*names, "resources/en/test.txt"):
        assert (app / name).read_bytes() == (source / name).read_bytes()
    assert not (app / "b360-update/ready.txt").exists()
    # Reject a corrupted package before touching the live app.
    ready(app, "0.1.0-dev.3", bundle)
    path = app / "b360-update/package.b360"
    data = bytearray(path.read_bytes()); data[-1] ^= 1; path.write_bytes(data)
    assert "VERIFICATION" in run(exe, "apply", app, False)
    assert (app / "blocklist.txt").read_bytes() == b"new blocklist"
    # Recover an interrupted replacement from persistent backups and journal.
    write(app / "b360-update/backup/blocklist.txt", b"previous working blocklist")
    write(app / "b360-update/transaction.txt", b"B360TXN1\n5\n1 system/Browser360-Menu.xex\n1 system/Browser360-Engine.xex\n1 system/Browser360-Updater.xex\n1 blocklist.txt\n1 resources/en/test.txt\n")
    for name in (*names[:3], "resources/en/test.txt"):
        write(app / "b360-update/backup" / name, b"XEX2" + b"p" * 50 if name.endswith(".xex") else b"previous resource")
    assert "ROLLED BACK" in run(exe, "recover", app, False)
    assert (app / "blocklist.txt").read_bytes() == b"previous working blocklist"
    assert not (app / "b360-update/transaction.txt").exists()
    print("PASS: package install, digest rejection, and interrupted rollback")
