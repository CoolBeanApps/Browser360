#include <xtl.h>
#include <stdio.h>

void DbgPrint(const char *format, ...);
void HalReturnToFirmware(unsigned int routine);

static int exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

int main(void)
{
    const char *installer = "game:\\b360-update\\installer.xex";
    if (exists(installer) &&
        (exists("game:\\b360-update\\transaction.txt") ||
         exists("game:\\b360-update\\ready.txt")))
        XLaunchNewImage(installer, 0);
    if (exists("game:\\Browser360-Menu.xex"))
        XLaunchNewImage("game:\\Browser360-Menu.xex", 0);
    DbgPrint("browser360: menu or updater could not launch\n");
    HalReturnToFirmware(1);
    return 1;
}
