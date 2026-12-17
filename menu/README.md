# Browser360 startup menu

The menu renders at 640 x 480 with D3D `Clear` rectangles. D-pad chooses a
card, A selects, B goes back, and Start launches the separate browser engine.
`default.xex` is the only file copied to a new writable install folder. On
first launch it unpacks the verified bundle using the updater, putting the
menu, engine, and updater under `system/` and the browser assets beside
`default.xex`. Later it opens `system/Browser360-Menu.xex` or resumes a queued
update. Keep the internal files and folders after the first install.
The browser's Back+Start exit launches the menu again rather than returning
to the dashboard. The engine source change is recorded in
`scripts/engine-return-to-menu.patch` against the saved engine checkpoint.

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
developer prereleases. It offers a download only when a release has an uploaded
`Browser360-vVERSION-Xbox360.b360` asset with a SHA-256 digest and bounded
size. Press A again to download it over certificate-checked HTTPS; the menu
streams it to disk, checks the size and SHA-256, then launches a separate
installer XEX. The download retries interrupted reads with an HTTP byte range
and reports a USB write failure separately. Checking never downloads by itself. No Google account, GitHub
token, password, cookie, or sign-in is required.

The installer verifies the package and every file before touching the live
application. It copies backups, records a recovery journal, replaces the menu,
engine, updater and resources, and commits at the end. The launcher can resume
an interrupted transaction and restore the old files. The stable launcher is
outside the update bundle to preserve the recovery entry point. An update that
removes a resource does not delete the old resource yet.

`scripts/build_onefile.sh` builds the menu and updater, packs the initial
bundle into `default.xex`, and writes the release bundle and JSON metadata.
`scripts/package_update.py` writes the complete `.b360` bundle and a JSON
manifest for inspection. Publish the bundle as an asset of a GitHub release
tagged `vVERSION`, with a version higher than the installed build. The release
API supplies the asset digest. The JSON asset is optional for the Xbox.

## Build status

The host navigation, release parser, package installation, checksum rejection,
and rollback tests pass. The launcher, menu and updater compile with the full
XDK and pass XEX structural checks. Actual GitHub HTTPS, flash/USB file moves,
graphics, and restart still require an Xbox 360 test. Moving to the one-file
layout requires one new copy of `default.xex` in a fresh writable folder;
the previous updater accepts only the old top-level file layout.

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
cc -DMENU_PREVIEW -O2 menu/main.c menu/report.c menu/updates.c menu/json.c \
   menu/qrcodegen.c -o /tmp/browser360-preview
/tmp/browser360-preview selftest
/tmp/browser360-preview report /tmp/report.ppm
```
