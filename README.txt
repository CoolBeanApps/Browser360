Browser360 0.1.0-dev.5 one-file Xbox 360 update test build

Install: copy only default.xex into a fresh writable folder on your USB drive
and launch it using your homebrew launcher. On first launch it extracts the
menu, engine, updater, and browser resources into that folder. Keep the internal
folders after installation. This requires a homebrew-capable console; it is not
a Windows .exe or a retail-dashboard application. No bridge is required.
Set the console clock correctly for HTTPS certificate validation.

New startup: default.xex is the only top-level executable. It starts the menu
or resumes an interrupted update. In the menu, D-pad changes
the selection; A opens Start Browsing or Settings; B backs out of Settings.
Start Browsing launches the engine from the internal system folder. The old
browser engine is included unchanged. Settings has a Browser360 bug-report QR
and a separate anonymous GitHub release version check. The report sends only
a short diagnostic text after you press A. In Updates, press A to check, then
A again to download a verified newer release. X checks again. Interrupted
downloads retry from the last written byte; USB write errors are identified.
The installer
backs up installed files and can roll back an interrupted update. No app account
or API token is required. The first install of this updater still requires USB.

The launcher, menu and updater passed XEX structural checks, but they have not
been tested on Xbox hardware. Confirm menu rendering and controls before trying
an update. Use a writable USB folder with room for a downloaded bundle, staging
and backup copies (at least 50 MB free for the present build). Keep the old
install available until the update succeeds on your console.

Implemented: three tabs, URL entry, pointer, history/back, stop/reload, scrolling,
daisy-wheel and QWERTY input, forms, HTML/CSS layout, Duktape JavaScript, PNG/JPEG/
GIF/BMP decoding, native HTTP/HTTPS, cookies, redirects, URL-encoded POST, gzip/
deflate, and built-in domain blocking. Blocking uses the bundled StevenBlack
hosts list (about 76,000 domains), not uBlock Origin.

Browser engine controls (after Start Browsing)
Left stick: pointer. A: click. Right stick: scroll. Y: address keyboard.
LB/RB: tabs. B: stop/back. X: reload. Right-stick click: toggle domain blocking.
Left-stick click: open/close keyboard for focused page field.
Typing: Back switches daisy/QWERTY. Daisy uses left stick plus A/B/X/Y.
QWERTY uses D-pad plus A. LB deletes; RB adds space; LT letters; RT symbols;
right-stick click changes case; Start navigates/submits; left-stick click closes.
Back + Start: exit to dashboard.

Logs: browser360.log and engine.log are written alongside the executable and
replaced on launch. Copy both after a failure before launching again. Requests,
initialization and recoverable errors are logged. Hard crashes, power loss, and
faults before file initialization may leave incomplete or missing logs. Logs can
include URLs and page content; inspect them before sharing.

Validation: both menu and engine XEX files pass structural checks. The menu
compiled with the full Xbox SDK and its host navigation self-test passed.
The actual frontend passed host-adapter tests for rendering, JavaScript DOM
updates, image decoding, input, form POST, tabs, blocking and keyboard switching.
The transport passed local HTTP/TLS and malformed-response tests with sanitizers.
The host adapter does not validate Xbox GPU presentation or hardware execution.
This integrated release has NOT been run on the console yet.

Limits: this uses NetSurf, not Firefox or Chromium. No WebExtensions/uBlock
Origin/Chrome Store. Modern web compatibility is limited; many complex sites
will fail. Document.title JavaScript binding is unimplemented in this engine.
No video, multipart uploads or download manager. Resource limit: 8 MiB; decoded
bitmap limit: 4 million pixels, maximum 4096 per dimension. Blocking is domain
based, not cosmetic filtering. Settings/session persistence is not implemented.

Source: supplied together with Browser360-Firefox-Port-Checkpoint.zip, containing
the integrated frontend, exact upstream source archives, patches and build
recipes. The historical checkpoint filename does not mean this is Firefox.
Engine code is GPLv2; dependency licenses are in licenses/ and source archives.
Microsoft SDK tools/libraries are not redistributed in the source package.
