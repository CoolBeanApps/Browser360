#include "core.h"
#include <xtl.h>
#include <stdio.h>
#include <string.h>
#include "../menu/font.h"
#include "../menu/update_paths.h"

void DbgPrint(const char *format, ...);
void HalReturnToFirmware(unsigned int routine);
static D3DDevice *device;
static D3DRECT pixels[2048];
static int pixel_count;
static void box(unsigned color, int x, int y, int width, int height)
{
    D3DRECT rect={x,y,x+width,y+height};
    D3DDevice_Clear(device,1,&rect,D3DCLEAR_TARGET,color,1.0f,0,FALSE);
}
static void letters(int x, int y, int scale, unsigned color, const char *value)
{
    const char *s;
    int row,col;
    for (;*value;++value) {
        char c=*value;
        const unsigned char *g;
        if (c>='a'&&c<='z') c=(char)(c-'a'+'A');
        s=strchr(FONT_CHARS,c);
        g=FONT[s ? (unsigned)(s-FONT_CHARS) : 0];
        for (row=0;row<7;++row) for (col=0;col<5;++col)
            if (g[row]&(0x10>>col)) {
                D3DRECT *p=&pixels[pixel_count++];
                p->x1=x+col*scale; p->y1=y+row*scale;
                p->x2=p->x1+scale; p->y2=p->y1+scale;
                if (pixel_count==2048) {
                    D3DDevice_Clear(device,pixel_count,pixels,D3DCLEAR_TARGET,color,1.0f,0,FALSE);
                    pixel_count=0;
                }
            }
        x+=6*scale;
    }
    if (pixel_count) {
        D3DDevice_Clear(device,pixel_count,pixels,D3DCLEAR_TARGET,color,1.0f,0,FALSE);
        pixel_count=0;
    }
}
static void screen(const char *phase,unsigned done,unsigned total,void *opaque)
{
    unsigned filled=total ? (unsigned)((unsigned long long)done*520/total) : 0;
    (void)opaque;
    if (!device) return;
    D3DDevice_Clear(device,0,NULL,D3DCLEAR_TARGET,0xFF10151C,1.0f,0,FALSE);
    box(0xFF5BD5A2,40,42,8,38);
    letters(61,43,3,0xFFF1F5F9,"BROWSER 360");
    letters(42,155,2,0xFFF1F5F9,"INSTALLING UPDATE");
    letters(42,215,1,0xFFA8BAC7,phase);
    box(0xFF24384A,40,264,520,20);
    box(0xFF5BD5A2,40,264,(int)filled,20);
    letters(42,342,1,0xFFA8BAC7,"KEEP THE CONSOLE POWERED ON");
    D3DDevice_Present(device);
}
static void start_screen(void)
{
    D3DPRESENT_PARAMETERS pp;
    memset(&pp,0,sizeof(pp));
    pp.BackBufferWidth=640; pp.BackBufferHeight=480;
    pp.BackBufferFormat=D3DFMT_A8R8G8B8; pp.BackBufferCount=1;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.Windowed=FALSE;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_ONE;
    Direct3D_CreateDevice(0,D3DDEVTYPE_HAL,NULL,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&device);
}

static void result(const char *message)
{
    FILE *f = fopen("game:\\b360-update\\last-result.txt", "wb");
    if (f) { fwrite(message, 1, strlen(message), f); fclose(f); }
    DbgPrint("browser360-updater: %s\n", message);
}

int main(void)
{
    char status[128] = {0};
    int okay;
    FILE *package;
    start_screen();
    screen("CHECKING PACKAGE",0,1,NULL);
    package = fopen("game:\\b360-update\\package.b360", "rb");
    if (package) fclose(package);
    if (!package) {
        strcpy(status,"PACKAGE NOT FOUND; CHECK APP FOLDER");
        okay = 0;
    } else okay = b360_apply_update("game:\\", status, sizeof(status),screen,NULL);
    result(status);
    screen(status,okay ? 1 : 0,1,NULL);
    Sleep(okay ? 1500 : 5000);
    if (!okay) {
        /* Recovery errors retain the journal for a retry from the menu. */
        FILE *journal = fopen("game:\\b360-update\\transaction.txt", "rb");
        if (!journal) remove("game:\\b360-update\\ready.txt");
        else fclose(journal);
    }
    if (okay || !strncmp(status, "PREVIOUS UPDATE ROLLED BACK", 27) ||
        !strncmp(status, "UPDATE PACKAGE FAILED", 21) ||
        !strncmp(status, "UPDATE REQUEST IS INVALID", 25))
        XLaunchNewImage("game:\\default.xex", 0);
    HalReturnToFirmware(1);
    return okay ? 0 : 1;
}
