// Browser 360 startup shell. Keep this renderer independent of the browser.
#ifdef MENU_PREVIEW
#include "preview_host.h"
#else
#include <xdk.h>
#include <excpt.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windef.h>
#include <winbase.h>
#include <xbox.h>
#include <d3d9.h>
#include <xinputdefs.h>
#endif
#include "font.h"
#include "qr_releases.h"

#ifndef MENU_PREVIEW
DWORD XInputGetState(DWORD user, XINPUT_STATE *state);
void DbgPrint(const char *fmt, ...);
void HalReturnToFirmware(unsigned int routine);
#endif

#define W 640
#define H 480
#define BG 0xFF10151C
#define PANEL 0xFF1B2430
#define PANEL_HI 0xFF24384A
#define ACCENT 0xFF5BD5A2
#define WHITE 0xFFF1F5F9
#define MUTED 0xFFA8BAC7
#define FAINT 0xFF697D8C

enum page { HOME, SETTINGS, REPORT, UPDATES, LAUNCH_ERROR };
static enum page page = HOME;
static int selected = 0;
static D3DDevice *device;
static D3DRECT rects[2048];
static int rect_count;

static void flush(D3DCOLOR color)
{
    if (rect_count) {
        D3DDevice_Clear(device, rect_count, rects, D3DCLEAR_TARGET,
                        color, 1.0f, 0, FALSE);
        rect_count = 0;
    }
}

static void box(D3DCOLOR color, int x, int y, int width, int height)
{
    D3DRECT r;
    if (width <= 0 || height <= 0) return;
    r.x1 = x; r.y1 = y; r.x2 = x + width; r.y2 = y + height;
    D3DDevice_Clear(device, 1, &r, D3DCLEAR_TARGET,
                    color, 1.0f, 0, FALSE);
}

static void releases_qr(int x, int y)
{
    int row, col;
    // 4-module quiet zone. Draw all dark modules in one Clear call.
    box(WHITE, x, y, 148, 148);
    for (row = 0; row < 29; ++row)
        for (col = 0; col < 29; ++col)
            if (RELEASES_QR[row] & (1UL << (28 - col))) {
                D3DRECT *r = &rects[rect_count++];
                r->x1 = x + 16 + col * 4;
                r->y1 = y + 16 + row * 4;
                r->x2 = r->x1 + 4;
                r->y2 = r->y1 + 4;
            }
    flush(BG);
}

static int glyph(char c)
{
    const char *p;
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    for (p = FONT_CHARS; *p; ++p) if (*p == c) return (int)(p - FONT_CHARS);
    return 0;
}

static void text(int x, int y, int scale, D3DCOLOR color, const char *s)
{
    int row, col;
    for (; *s; ++s) {
        const unsigned char *g = FONT[glyph(*s)];
        for (row = 0; row < 7; ++row)
            for (col = 0; col < 5; ++col)
                if (g[row] & (0x10 >> col)) {
                    D3DRECT *r;
                    if (rect_count == 2048) flush(color);
                    r = &rects[rect_count++];
                    r->x1 = x + col * scale; r->y1 = y + row * scale;
                    r->x2 = r->x1 + scale; r->y2 = r->y1 + scale;
                }
        x += 6 * scale;
    }
    flush(color);
}

static void card(int y, int active, const char *title, const char *detail)
{
    box(active ? PANEL_HI : PANEL, 37, y, 566, 88);
    box(active ? ACCENT : FAINT, 37, y, 5, 88);
    text(56, y + 17, 2, WHITE, title);
    text(56, y + 52, 1, MUTED, detail);
    if (active) text(565, y + 29, 2, ACCENT, "+");
}

static void frame(void)
{
    D3DDevice_Clear(device, 0, NULL, D3DCLEAR_TARGET, BG, 1.0f, 0, FALSE);
    box(ACCENT, 37, 31, 8, 38);
    text(57, 30, 3, WHITE, "BROWSER 360");
    text(39, 80, 1, MUTED, "A SIMPLE START FOR THE XBOX 360 WEB");
    box(FAINT, 37, 106, 566, 1);

    if (page == HOME) {
        card(133, selected == 0, "START BROWSING",
             "OPEN THE EXPERIMENTAL BROWSER ENGINE");
        card(233, selected == 1, "SETTINGS",
             "BUG REPORTS AND SOFTWARE UPDATES");
        text(38, 366, 1, FAINT, "BROWSER RENDERING IS STILL EXPERIMENTAL");
        text(38, 440, 1, MUTED, "A SELECT     START BROWSE");
    } else if (page == SETTINGS) {
        text(38, 119, 2, WHITE, "SETTINGS");
        card(162, selected == 0, "REPORT A BUG",
             "PHONE QR INTAKE - INTEGRATION PENDING");
        card(262, selected == 1, "CHECK FOR UPDATES",
             "GITHUB RELEASE CHECK - INTEGRATION PENDING");
        text(38, 440, 1, MUTED, "A SELECT     B BACK");
    } else if (page == REPORT) {
        text(38, 129, 2, WHITE, "REPORT A BUG");
        box(PANEL, 37, 169, 566, 188);
        box(ACCENT, 37, 169, 5, 188);
        text(57, 192, 1, WHITE, "QR REPORT LINK IS NOT ACTIVE YET");
        text(57, 228, 1, MUTED, "THE CURRENT PHONE INTAKE IS FOR JELLYFIN.");
        text(57, 250, 1, MUTED, "BROWSER 360 NEEDS ITS OWN REPORT ROUTE.");
        text(57, 286, 1, FAINT, "NO REPORT HAS BEEN SENT.");
        text(38, 440, 1, MUTED, "B BACK TO SETTINGS");
    } else if (page == UPDATES) {
        text(38, 129, 2, WHITE, "CHECK FOR UPDATES");
        box(PANEL, 37, 169, 566, 188);
        box(ACCENT, 37, 169, 5, 188);
        text(57, 192, 1, WHITE, "SCAN FOR GITHUB RELEASES");
        text(57, 228, 1, MUTED, "CURRENT BUILD: MENU PREVIEW");
        text(57, 264, 1, MUTED, "AUTOMATIC CHECK IS PENDING.");
        text(57, 300, 1, FAINT, "NO NETWORK REQUEST WAS MADE.");
        releases_qr(432, 189);
        text(38, 440, 1, MUTED, "B BACK TO SETTINGS");
    } else {
        text(38, 129, 2, WHITE, "COULD NOT OPEN BROWSER");
        box(PANEL, 37, 169, 566, 135);
        text(57, 194, 1, MUTED, "KEEP BROWSER360-ENGINE.XEX BESIDE DEFAULT.XEX.");
        text(57, 231, 1, FAINT, "THE MENU IS STILL RUNNING.");
        text(38, 440, 1, MUTED, "B BACK TO HOME");
    }
    D3DDevice_Present(device);
}

static void browse(void)
{
#ifndef MENU_PREVIEW
    FILE *engine = fopen("game:\\Browser360-Engine.xex", "rb");
    if (!engine) {
        page = LAUNCH_ERROR;
        return;
    }
    fclose(engine);
    // On a successful launch this call does not return. The existing browser
    // remains a separate XEX so menu rendering cannot corrupt its startup.
    XLaunchNewImage("game:\\Browser360-Engine.xex", 0);
    DbgPrint("browser360-menu: XLaunchNewImage unexpectedly returned\n");
    page = LAUNCH_ERROR;
#else
    page = LAUNCH_ERROR;
#endif
}

static void activate(void)
{
    if (page == HOME) {
        if (selected == 0) browse();
        else { page = SETTINGS; selected = 0; }
    } else if (page == SETTINGS) {
        page = selected == 0 ? REPORT : UPDATES;
    }
}

static void back(void)
{
    if (page == SETTINGS || page == LAUNCH_ERROR) {
        page = HOME; selected = 0;
    } else if (page == REPORT || page == UPDATES) {
        int from_report = page == REPORT;
        page = SETTINGS; selected = from_report ? 0 : 1;
    }
}

#ifdef MENU_PREVIEW
int main(int argc, char **argv)
{
    device = preview_device();
    if (argc == 2 && strcmp(argv[1], "selftest") == 0) {
        page = HOME; selected = 1; activate();
        if (page != SETTINGS || selected != 0) return 1;
        activate(); back();
        if (page != SETTINGS || selected != 0) return 1;
        selected = 1; activate(); back();
        if (page != SETTINGS || selected != 1) return 1;
        back();
        return page == HOME && selected == 0 ? 0 : 1;
    }
    if (argc != 3) return 2;
    if (strcmp(argv[1], "home") == 0) page = HOME;
    else if (strcmp(argv[1], "settings") == 0) page = SETTINGS;
    else if (strcmp(argv[1], "report") == 0) page = REPORT;
    else if (strcmp(argv[1], "updates") == 0) page = UPDATES;
    else return 2;
    frame();
    return preview_save(argv[2]) ? 0 : 1;
}
#else
int main(void)
{
    D3DPRESENT_PARAMETERS pp;
    XINPUT_STATE pad;
    WORD old_buttons = 0;
    int ready = 0;
    HRESULT hr;

    memset(&pp, 0, sizeof(pp));
    pp.BackBufferWidth = W;
    pp.BackBufferHeight = H;
    pp.BackBufferFormat = D3DFMT_A8R8G8B8;
    pp.BackBufferCount = 1;
    pp.MultiSampleType = D3DMULTISAMPLE_NONE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.Windowed = FALSE;
    pp.EnableAutoDepthStencil = TRUE;
    pp.AutoDepthStencilFormat = D3DFMT_D24S8;
    pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    hr = Direct3D_CreateDevice(0, D3DDEVTYPE_HAL, NULL,
                               D3DCREATE_HARDWARE_VERTEXPROCESSING,
                               &pp, &device);
    if (hr < 0 || !device) {
        DbgPrint("browser360-menu: Direct3D_CreateDevice failed\n");
        HalReturnToFirmware(1);
        return 1;
    }

    for (;;) {
        WORD buttons = 0, pressed;
        frame();
        memset(&pad, 0, sizeof(pad));
        if (XInputGetState(0, &pad) == ERROR_SUCCESS)
            buttons = pad.Gamepad.wButtons;
        // Ignore the button that was held while launching the title.
        if (!ready) {
            if (!buttons) ready = 1;
            old_buttons = buttons;
            continue;
        }
        pressed = buttons & ~old_buttons;
        old_buttons = buttons;
        if ((page == HOME || page == SETTINGS) &&
            (pressed & (XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN)))
            selected = 1 - selected;
        if (pressed & XINPUT_GAMEPAD_B) back();
        else if (pressed & XINPUT_GAMEPAD_A) activate();
        else if ((pressed & XINPUT_GAMEPAD_START) && page == HOME) browse();
    }
}
#endif
