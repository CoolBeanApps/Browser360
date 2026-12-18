// Host-only pixel implementation of the D3D Clear calls used by the menu.
#ifndef BROWSER360_PREVIEW_HOST_H
#define BROWSER360_PREVIEW_HOST_H
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
typedef uint32_t D3DCOLOR;
typedef struct { int x1, y1, x2, y2; } D3DRECT;
typedef struct { int unused; } D3DDevice;
#define D3DCLEAR_TARGET 1
#define FALSE 0
static uint32_t pixels[480][640];
static D3DDevice fake_device;
static D3DDevice *preview_device(void) { return &fake_device; }
static void D3DDevice_Clear(D3DDevice *dev, int count, const D3DRECT *rects,
                            int flags, D3DCOLOR color, float z, int stencil,
                            int edram)
{
    int i, x, y;
    (void)dev; (void)flags; (void)z; (void)stencil; (void)edram;
    if (!count) {
        for (y = 0; y < 480; ++y)
            for (x = 0; x < 640; ++x) pixels[y][x] = color;
        return;
    }
    for (i = 0; i < count; ++i)
        for (y = rects[i].y1; y < rects[i].y2 && y < 480; ++y)
            for (x = rects[i].x1; x < rects[i].x2 && x < 640; ++x)
                if (x >= 0 && y >= 0) pixels[y][x] = color;
}
static void D3DDevice_Present(D3DDevice *dev) { (void)dev; }
static int preview_save(const char *path)
{
    FILE *out = fopen(path, "wb");
    int x, y;
    if (!out) return 0;
    fprintf(out, "P6\n640 480\n255\n");
    for (y = 0; y < 480; ++y)
        for (x = 0; x < 640; ++x) {
            uint32_t color = pixels[y][x];
            fputc((color >> 16) & 255, out);
            fputc((color >> 8) & 255, out);
            fputc(color & 255, out);
        }
    return fclose(out) == 0;
}
#endif
