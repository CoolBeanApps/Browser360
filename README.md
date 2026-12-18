# Browser 360

## dev.16 performance and menu return test

Dev.15 made the browser output somewhat more readable on an Xbox, but the
screen remained slow and LT + RT + Start crashed. Dev.16 keeps the same
graphical output and reduces needless work: it draws on page or controller
changes, limits drawing to about ten frames per second, and stops animated
images. Every five seconds, `browser360.log` records one frame's elapsed time,
Clear call count, and rectangle count. On the menu shortcut it logs the file
check and GPU idle step before launching `game:\\default.xex`. This build is
still a console test; it does not establish the cause of the crash.

The incremental engine change is `scripts/engine-demand-render-and-exit.patch`
against the dev.15 source. The downloadable package updates the entire app.

## dev.15 display test

This build keeps the existing NetSurf HTML parser and layout engine. The
browser's Xbox display path now presents through the same D3D back buffer calls
as the working startup menu. To keep this first test simple, it shows a
640×360, 16-colour version of the page with black bars above and below. This
is a diagnostic rendering path, not a finished browser: colours and fine text
will be limited, and complex pages can render slowly. The LT + RT + Start
shortcut launches the startup menu directly from the browser loop.

The engine change is recorded in `scripts/engine-safe-present.patch` against
the dev.14 engine source checkpoint. Build output includes only one dashboard
entry, `Browser360/default.xex`; the engine and updater live in `system/`.
Use **Check for Updates** to install the dev.15 package from the public GitHub
release, or extract the ZIP for a fresh USB install. Console rendering and
return to menu still require a hardware test.

## Startup menu preview

The next rendering test is a small Xbox 360 startup menu. It puts **Start
Browsing**, **Check for Updates**, and **Settings** on screen before starting the
existing browser engine. See [menu/README.md](menu/README.md) and the actual-frame
host previews in `menu/preview/`. Extract the release ZIP to a fresh writable
folder, then launch `Browser360/default.xex`. Supporting files are included in
`Browser360/system/` and `Browser360/resources/`; nothing installs or downloads
on first launch. The menu and updater XEX files are cross-compiled
with the full Xbox SDK and pass structural checks;
console display and controller behavior still need a hardware test. The
existing browser engine remains available as `Browser360-Engine.xex`.

The current source includes a Browser360 bug-report QR and a public GitHub
release check. The phone form accepts its report ID and application details.
The native HTTPS additions compile but have not been tested on console. The
update screen checks public GitHub release assets, downloads only after A is
pressed, checks their size and SHA-256, and hands off to a recoverable installer.
The first install of this build still needs USB; subsequent releases can use
the GitHub flow if the console test succeeds. No account or embedded credentials.

Hey, Christian here.

The goal of this project is pretty simple: make a functioning web browser for the Xbox 360.

I cannot begin to tell you how early in development this application currently is.

In fact, every time I think about this project, I'm reminded of an old advertisement supposedly placed by Antarctic explorer Ernest Shackleton looking for crew members for an expedition:

> "Men wanted for hazardous journey. Low wages, bitter cold, long hours of complete darkness. Safe return doubtful. Honour and recognition in event of success."

That's pretty much where we're at.

## Current Development Status

**Pre-Alpha | Experimental | Not Functional**

To call this application unstable would be underselling it.

**This application does not even compile properly**

If you load it onto your xbox 360, you see a pacman endscreen.

There is no functional browser here for you to download and start browsing the internet with. We're not there yet. We're not even particularly close.

## So, What's the Problem?

Everything I've encountered so far suggests that getting a reasonably functional web browser running on the Xbox 360 is going to be an absolute nightmare, if it's even possible at all. It has 512MB of RAM and I'm vibecoding this bitch using an SDK that I can't compile properly without doing a lot of shit to my xbox. And plugging a usb into my xbox every time to test iterations is tiresome.

Maybe we can get something extremely lightweight working.

Or maybe this whole thing is a complete waste of time.

## What's Next?

There's a very real possibility that the Xbox 360's hardware limitations will make this project impractical. But I'd still like to see how far I can push it.

After all, we put a man on the fucking moon.

Surely we can get an Xbox 360 to load the spacejam website.

Anyway, that's where this project currently stands.

**- Christian**

---

*Browser 360 is an experimental, unofficial project and is not affiliated with or endorsed by Microsoft.*
