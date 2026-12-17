#!/usr/bin/env python3
"""Install a real release bundle over the previous USB ZIP on a host."""
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile
import hashlib
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> None:
    if len(sys.argv) != 4:
        raise SystemExit("usage: test_release_update.py OLD.zip NEW.b360 NEW_FOLDER")
    old_zip, bundle, source = map(Path, sys.argv[1:])
    with TemporaryDirectory(prefix="browser360-real-update-") as directory:
        root = Path(directory)
        with ZipFile(old_zip) as archive:
            archive.extractall(root)
        app = root / "Browser360"
        assert (app / "default.xex").read_bytes()[:4] == b"XEX2"
        assert (app / "default.xex").read_bytes() != (source / "default.xex").read_bytes()
        assert not (app / "system/Browser360-Menu.xex").exists()
        update_dir = app / "b360-update"
        assert not update_dir.exists()  # A fresh launch has nothing to install.
        update_dir.mkdir()
        (update_dir / "package.b360").write_bytes(bundle.read_bytes())
        version = bundle.name.removeprefix("Browser360-v").removesuffix("-Xbox360.b360")
        (update_dir / "ready.txt").write_text(
            f"B360READY1\n{version}\n{bundle.stat().st_size}\n{digest(bundle)}\n")
        mbed = ROOT / "menu/vendor/mbedtls"
        exe = root / "updater-host"
        subprocess.run(["cc", "-DB360_HOST", '-DMBEDTLS_CONFIG_FILE="mbedtls_config_xbox.h"',
                        "-I" + str(mbed / "include"), "-I" + str(ROOT / "menu/vendor/x360https"),
                        str(ROOT / "updater/core.c"), str(ROOT / "updater/host_main.c"),
                        str(mbed / "library/sha256.c"), str(mbed / "library/platform_util.c"),
                        "-o", str(exe)], check=True)
        # Xbox game: follows the running XEX's directory. The old helper lived
        # under b360-update/, so its game: root could no longer see ready.txt.
        wrong_root = subprocess.run([str(exe), "apply", str(update_dir) + "/"],
                                    capture_output=True, text=True)
        assert wrong_root.returncode != 0 and "UPDATE REQUEST IS INVALID" in wrong_root.stdout
        result = subprocess.run([str(exe), "apply", str(app) + "/"],
                                check=True, capture_output=True, text=True)
        assert "INSTALLED" in result.stdout
        for item in source.rglob("*"):
            if item.is_file():
                relative = item.relative_to(source)
                assert digest(app / relative) == digest(item), relative
        assert not (update_dir / "ready.txt").exists()
        print(f"PASS: old ZIP updated to {version}, including default.xex and all support files")


if __name__ == "__main__":
    main()
