# Browser 360 startup menu (render-first milestone)

This is a small, independent Xbox 360 title designed to isolate the display
problem from the browser engine. Its 640 x 480 screen uses only D3D `Clear`
rectangles and a compiled-in 5 x 7 font. It needs no texture, shader, font
file, browser initialization, network connection, or saved configuration.

`main.c` starts on **Start Browsing**. D-pad up/down selects a card, A opens
it, B returns from Settings, and Start can open the browser engine from the
home screen. The engine is expected beside the menu as
`Browser360-Engine.xex`; the old engine binary is not changed. It is launched
from the title's `game:` mount.

The Settings screen displays **Report a Bug** and **Check for Updates**. The
update screen has a real, static QR pointing to the Browser 360 GitHub releases
page, so a phone can check for builds now. Automatic console-side checking
still needs an Xbox HTTPS client and a release metadata policy. The existing
phone bug intake API is Jellyfin-specific and has no Browser 360 app routing;
an unmodified QR would file reports against the wrong app. Its screen clearly
marks that integration pending. Neither setting claims to have contacted a
server from the console.

Build with the patched Xenon ABI LLVM/OXDK and a complete Xbox 360 XDK:

```sh
make OXDK_DIR=/path/to/oxdk \
     OXDK_LLVM=/path/to/patched-llvm \
     XDK_DIR=/path/to/installed/XDK
```

The XDK has two case-mismatched includes on Linux. In the extracted SDK's
`include/xbox` directory, create `PPCIntrinsics.h` -> `ppcintrinsics.h` and
`VectorIntrinsics.h` -> `vectorintrinsics.h` symlinks before building. When
using the split Browser360 Clang 22 frontend and backend checkpoint, set
`CLANG` to this folder's `xbox360-clang`, `BROWSER360_LLVM` to the frontend,
`BROWSER360_LLC` to the backend's `bin/llc`, `BROWSER360_OXDK` to OXDK,
`OXDK_LLVM`/`LLVM_PREFIX` to the frontend, and `XDK_DIR` to the installed
SDK. The XDK and compiler binaries are not redistributed here.

Package the resulting menu XEX as `default.xex`, put the existing browser XEX
beside it as `Browser360-Engine.xex`, and keep `resources/` in the same folder.
Do not replace the shipped `default.xex` until a menu build and hardware test
confirm that `XLaunchNewImage` resolves the sibling path on the target console.

The `preview/` images are design previews, not Xbox hardware captures. The
first hardware test should confirm the home screen appears, that D-pad input
changes the highlight, and that Settings and B work before launching the
engine. Record whether the menu itself renders correctly separately from the
engine's existing display corruption.
