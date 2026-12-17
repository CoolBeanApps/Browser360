# Browser360 startup menu

The menu renders at 640 x 480 with D3D `Clear` rectangles. D-pad chooses a
card, A selects, B goes back, and Start launches the separate browser engine.
The top-level `default.xex` is the menu. The release ZIP includes
`system/Browser360-Engine.xex`, `system/Browser360-Updater.xex`, the blocklist,
and `resources/`. Copy the whole folder. Launching the app immediately shows
Start Browsing, Check for Updates, and Settings. No first-launch installation
or GitHub request occurs. Only an already queued, interrupted update triggers
recovery before the menu. Keep the support files and folders with `default.xex`.
In the browser, hold LT and RT and press Start to return to this menu. The
previous Back+Start shortcut still works. The engine source changes are
recorded in `scripts/engine-return-to-menu.patch` and
`scripts/engine-frontbuffer-and-exit.patch` against the saved checkpoint. The
dev.15 replacement is `scripts/engine-safe-present.patch`, applied after the
dev.14 source changes.

Dev.16 adds `scripts/engine-demand-render-and-exit.patch` after the dev.15
source. It keeps the graphical browser output but draws only when the page or
controller changes, limits redraws to about ten per second, and records the
render cost in `browser360.log`. The return shortcut checks for the menu file,
waits for GPU work to finish, and logs the stage reached before title launch.
Its crash still needs an Xbox test and the logs from the failing build.

The dev.14 swap-texture path produced a black corrupted screen on the console.
The dev.15 diagnostic renderer leaves NetSurf's HTML parsing and RAM layout
intact, then downsamples the painted frame to 640 x 360 in 16 colours. It draws
that frame with D3D `Clear` rectangles and `Present`, like the working menu,
and skips NetSurf teardown when returning to the menu. This may render complex
pages slowly and is not a final display pipeline. It compiles and passes XEX
structure checks; console rendering and the shortcut still need direct tests.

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
HTTPS. It scans release pages and compares published tags with the compiled version, including
developer prereleases. It offers a download only when a release has an uploaded
`Browser360-vVERSION-Xbox360.b360` asset with a SHA-256 digest and bounded
size. Press A again to download it over certificate-checked HTTPS; the menu
streams it to disk, checks the size and SHA-256, then launches a separate
installer XEX from the same app directory as `default.xex`. Keeping the helper
in that directory preserves the `game:` root across the title switch. The
temporary helper is removed when the menu returns. The download retries interrupted reads with an HTTP byte range
and reports a USB write failure separately. Checking never downloads by itself. No Google account, GitHub
token, password, cookie, or sign-in is required.

The installer verifies the package and every file before touching the live
application. It copies backups, records a recovery journal, replaces
`default.xex`, the engine, updater and resources, and commits at the end. A
separate temporary installer runs while `default.xex` is replaced. The menu
can resume an interrupted transaction and restore the old files on next start.
An update that removes a resource does not delete the old resource yet.

`scripts/build_folder.sh` builds the menu and updater, creates a complete ZIP
for USB installation, and writes the release bundle and JSON metadata.
`scripts/package_update.py` writes the complete `.b360` bundle and a JSON
manifest for inspection. Publish the bundle as an asset of a GitHub release
tagged `vVERSION`, with a version higher than the installed build. The release
API supplies the asset digest. The JSON asset is optional for the Xbox.
`scripts/test_release_update.py OLD.zip NEW.b360 NEW_FOLDER` checks a real
full-package install on a host, including replacement of `default.xex`.

## Build status

The host navigation, release parser, package installation, checksum rejection,
and rollback tests pass. The menu and updater compile with the full XDK and
pass XEX structural checks. Actual GitHub HTTPS, USB file moves, graphics,
and restart still require an Xbox 360 test. This folder layout needs one USB
install in a fresh writable folder; the one-file bootstrap's updater accepts
only its previous internal layout.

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
