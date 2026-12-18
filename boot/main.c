#include <xtl.h>
#include <stdio.h>
#include <string.h>
#include "package.h"

void DbgPrint(const char *format, ...);
void HalReturnToFirmware(unsigned int routine);

extern const unsigned char b360_package_start[], b360_package_end[];

static int exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static unsigned le16(const unsigned char *p) { return p[0] | (unsigned)p[1] << 8; }
static unsigned le32(const unsigned char *p) { return le16(p) | le16(p+2) << 16; }

static int write_file(const char *path, const unsigned char *data, unsigned length)
{
    FILE *f = fopen(path, "wb");
    unsigned offset = 0;
    int ok;
    if (!f) return 0;
    while (offset < length) {
        unsigned take = length-offset;
        if (take > 32768) take = 32768;
        if (fwrite(data+offset, 1, take, f) != take) break;
        offset += take;
    }
    ok = offset == length && !fflush(f);
    if (fclose(f)) ok = 0;
    return ok;
}

/* Unpack only the updater helper. It verifies and installs the full embedded
   bundle with the same journal and rollback used by online updates. */
static int prepare_first_install(void)
{
    const unsigned char *p = b360_package_start;
    const unsigned char *end = b360_package_end;
    const char *installer = "game:\\b360-update\\installer.xex";
    unsigned count, i, size = (unsigned)(end-p);
    FILE *ready;
    if (size != B360_PACKAGE_SIZE || size < 16 || memcmp(p,"B360UPD1",8) ||
        p[8] != sizeof(B360_BOOT_VERSION)-1 ||
        (unsigned)(end-p) < 11+p[8] ||
        memcmp(p+11,B360_BOOT_VERSION,p[8])) return 0;
    count = le16(p+9);
    p += 11 + p[8];
    if (count < 5 || count > 160) return 0;
    if (!CreateDirectoryA("game:\\b360-update",NULL) &&
        GetLastError() != ERROR_ALREADY_EXISTS) return 0;
    for (i=0;i<count;++i) {
        unsigned name_len, file_len;
        if ((unsigned)(end-p) < 38) return 0;
        name_len=le16(p); file_len=le32(p+2); p+=38;
        if (!name_len || name_len > 200 || (unsigned)(end-p) < name_len ||
            (unsigned)(end-p-name_len) < file_len) return 0;
        if (name_len == sizeof("system/Browser360-Updater.xex")-1 &&
            !memcmp(p,"system/Browser360-Updater.xex",name_len)) {
            if (file_len < 4 || memcmp(p+name_len,"XEX2",4) ||
                !write_file("game:\\b360-update\\installer.part",p+name_len,file_len)) return 0;
            remove(installer);
            if (rename("game:\\b360-update\\installer.part",installer)) return 0;
        }
        p+=name_len+file_len;
    }
    if (p != end || !exists(installer) ||
        !write_file("game:\\b360-update\\package.part",b360_package_start,size)) return 0;
    remove("game:\\b360-update\\package.b360");
    if (rename("game:\\b360-update\\package.part",
               "game:\\b360-update\\package.b360")) return 0;
    ready=fopen("game:\\b360-update\\ready.part","wb");
    if (!ready) return 0;
    if (fprintf(ready,"B360READY1\n%s\n%u\n%s\n",B360_BOOT_VERSION,
                size,B360_PACKAGE_SHA256)<0 || fflush(ready)) {
        fclose(ready); return 0;
    }
    if (fclose(ready)) return 0;
    remove("game:\\b360-update\\ready.txt");
    return rename("game:\\b360-update\\ready.part",
                  "game:\\b360-update\\ready.txt") == 0;
}

int main(void)
{
    const char *installer = "game:\\b360-update\\installer.xex";
    if (exists(installer) &&
        (exists("game:\\b360-update\\transaction.txt") ||
         exists("game:\\b360-update\\ready.txt")))
        XLaunchNewImage(installer, 0);
    if (exists("game:\\system\\Browser360-Menu.xex"))
        XLaunchNewImage("game:\\system\\Browser360-Menu.xex", 0);
    if (prepare_first_install()) XLaunchNewImage(installer, 0);
    DbgPrint("browser360: could not start or unpack the one-file installer\n");
    HalReturnToFirmware(1);
    return 1;
}
