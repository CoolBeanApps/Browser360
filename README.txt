Browser360 v0.2 EXPERIMENTAL - native Xbox 360 browser

Install: copy this entire Browser360 folder to a writable USB drive and launch
its default.xex using your homebrew launcher. Keep resources and blocklist.txt
beside default.xex. This requires a homebrew-capable console; it is not a Windows
.exe or a retail-dashboard application. The connection is direct, with no bridge.
Set the console clock correctly for HTTPS certificate validation.

Implemented: three tabs, URL entry, pointer, history/back, stop/reload, scrolling,
daisy-wheel and QWERTY input, forms, HTML/CSS layout, Duktape JavaScript, PNG/JPEG/
GIF/BMP decoding, native HTTP/HTTPS, cookies, redirects, URL-encoded POST, gzip/
deflate, and built-in domain blocking. Blocking uses the bundled StevenBlack
hosts list (about 76,000 domains), not uBlock Origin.

Controls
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

Validation: the integrated native XEX compiles and passes structural checks.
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
