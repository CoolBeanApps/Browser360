# Browser360 startup menu

The menu renders at 640 x 480 with D3D `Clear` rectangles. D-pad chooses a
card, A selects, B goes back, and Start launches the separate browser engine.
`Browser360-Engine.xex` and `resources/` must stay beside `default.xex`.

## Report a Bug

Opening the report page creates a fresh 128-bit ID with `XNetRandom`, uses the
Xbox UTC date, and encodes a phone URL for `https://coolbeanapps.lol/bug-report/`
with `utm_application=Browser360`, `utm_version`, `utm_date`, and `utm_id`.
Pressing A sends a short UTF-8 diagnostic text with the same ID to the v2
receiver's HTTPS `PUT /api/bug-reports/<id>/upload.txt`. The phone supplies the
user's description. No report is uploaded just by opening Settings. This
intentionally omits browsing history, cookies, saved files, and credentials.

The new HTTPS client uses mbedTLS 2.16 and a copied CA bundle from the MIT
licensed `HG-ERIK/x360-homebrew-libs` project. It verifies the hostname and
certificate dates. An Xbox with an invalid clock must set the clock before
uploading. The request is bounded and rejects redirects.

## Updates

Press A on Check for Updates to query the public GitHub releases API over
HTTPS. It compares published release tags with the compiled version, including
developer prereleases. This is an anonymous GET request with no Google account,
GitHub token, password, cookie, or sign-in. The updater is **not
complete**: this build does not download, verify, replace files, or restart.
The UI says so rather than calling a QR link an installer. A future installer
must verify asset hashes, stage complete packages, preserve a backup, and run
as a separate XEX so it can replace the menu and browser executables safely.

`scripts/package_update.py` specifies the complete release bundle: the new
`default.xex` menu, `Browser360-Engine.xex`, `Browser360-Updater.xex`,
`blocklist.txt`, and `resources/`. It writes a ZIP and per-file SHA-256 manifest
for public GitHub release assets. It refuses to package until the separate
updater XEX exists. Console-side downloading, recovery, and installation are
still outstanding; the packager alone does not add them.

## Build status

The host preview compiles and its menu navigation self-test passes. The native
menu, QR, HTTPS, and GitHub release-check code now compiles with the full XDK;
the resulting XEX passes the OXDK structural checker. Console display,
controller behavior, HTTPS requests, and launch of the separate engine still
require an Xbox 360 test. A successful build is not evidence of those runtime
behaviors. Do not publish it as a working automatic updater: downloads and
installation are not yet implemented.

Build with patched Xenon ABI LLVM/OXDK and a complete Xbox 360 XDK:

```sh
make OXDK_DIR=/path/to/oxdk OXDK_LLVM=/path/to/patched-llvm \
     XDK_DIR=/path/to/installed/XDK
```

The extracted SDK needs symlinks `PPCIntrinsics.h -> ppcintrinsics.h` and
`VectorIntrinsics.h -> vectorintrinsics.h` under `XDK/include/xbox` on Linux.
Use this folder's `xbox360-clang` wrapper with the split Browser360 LLVM
frontend and backend per the previous build checkpoint.

The preview is built with:

```sh
cc -DMENU_PREVIEW -O2 menu/main.c menu/report.c menu/updates.c \
   menu/qrcodegen.c -o /tmp/browser360-preview
/tmp/browser360-preview selftest
/tmp/browser360-preview report /tmp/report.ppm
```
