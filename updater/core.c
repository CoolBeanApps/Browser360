#include "core.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mbedtls/sha256.h"
#include "../menu/compat.h"

#ifdef B360_HOST
#include <sys/stat.h>
#include <errno.h>
static int make_dir(const char *path) { return mkdir(path, 0700) == 0 || errno == EEXIST; }
#define SEP '/'
#else
#include <xtl.h>
static int make_dir(const char *path) { return CreateDirectoryA(path, NULL) || GetLastError() == ERROR_ALREADY_EXISTS; }
#define SEP '\\'
#endif

#define LIMIT_FILES 160
#define LIMIT_PACKAGE (256U * 1024U * 1024U)
#define LIMIT_FILE (128U * 1024U * 1024U)
#define ROOT_LIMIT 240
#define PATH_LIMIT 200
#define COPY_BUFFER 32768

typedef struct { char path[PATH_LIMIT + 1]; unsigned size; unsigned char sha[32]; int existed; } Entry;
static Entry entries[LIMIT_FILES];
static unsigned entry_count;
static char version[48], package_sha[65];
static unsigned package_size;
static char buffer[COPY_BUFFER];

static int fail(char *status, size_t cap, const char *message)
{
    if (status && cap) { strncpy(status, message, cap-1); status[cap-1] = 0; }
    return 0;
}

static int full(const char *root, const char *name, char *out, size_t capacity)
{
    size_t i, a = strlen(root), b = strlen(name);
    if (a < 2 || a + b + 1 > capacity || a + b > ROOT_LIMIT + PATH_LIMIT) return 0;
    memcpy(out, root, a);
    for (i = 0; i < b; ++i) out[a+i] = name[i] == '/' ? SEP : name[i];
    out[a+b] = 0;
    return 1;
}

static int parents(char *path)
{
    char *p = path;
    while (*p) {
        if ((*p == '/' || *p == '\\') && p > path && p[1]) {
            char c = *p;
            if (p[-1] != ':' && p != path + 1) {
                *p = 0;
                if (!make_dir(path)) { *p = c; return 0; }
                *p = c;
            }
        }
        ++p;
    }
    return 1;
}

static int path_ok(const char *path)
{
    const char *p = path;
    size_t n = strlen(path);
    if (!n || n > PATH_LIMIT || path[0] == '/' || strstr(path, "..") ||
        strstr(path, "//") || path[n-1] == '/') return 0;
    if (!strcmp(path, "system/Browser360-Menu.xex") ||
        !strcmp(path, "system/Browser360-Engine.xex") ||
        !strcmp(path, "system/Browser360-Updater.xex") ||
        !strcmp(path, "blocklist.txt")) return 1;
    if (strncmp(path, "resources/", 10)) return 0;
    for (; *p; ++p)
        if (!(isalnum((unsigned char)*p) || *p == '_' || *p == '-' ||
              *p == '.' || *p == '/')) return 0;
    return 1;
}

static int is_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int copy_file(const char *src, const char *dst)
{
    char temporary[ROOT_LIMIT + PATH_LIMIT + 32];
    FILE *in = NULL, *out = NULL;
    size_t n;
    int ok = 0;
    if (strlen(dst) + 6 >= sizeof(temporary)) return 0;
    strcpy(temporary, dst); strcat(temporary, ".part");
    if (!parents(temporary)) return 0;
    in = fopen(src, "rb"); out = fopen(temporary, "wb");
    if (!in || !out) goto done;
    while ((n = fread(buffer, 1, sizeof(buffer), in)) != 0)
        if (fwrite(buffer, 1, n, out) != n) goto done;
    if (ferror(in) || fflush(out)) goto done;
    ok = 1;
done:
    if (in && fclose(in)) ok = 0;
    if (out && fclose(out)) ok = 0;
    if (!ok) { remove(temporary); return 0; }
    remove(dst);
    if (rename(temporary, dst)) { remove(temporary); return 0; }
    return 1;
}

static int hash_file(const char *path, unsigned char result[32], unsigned *length)
{
    mbedtls_sha256_context sha;
    FILE *f = fopen(path, "rb");
    size_t n;
    unsigned total = 0;
    int ok = 1;
    if (!f) return 0;
    mbedtls_sha256_init(&sha);
    if (mbedtls_sha256_starts_ret(&sha, 0)) ok = 0;
    while (ok && (n = fread(buffer, 1, sizeof(buffer), f)) != 0) {
        if (n > LIMIT_PACKAGE - total || mbedtls_sha256_update_ret(&sha, (unsigned char *)buffer, n)) ok = 0;
        else total += (unsigned)n;
    }
    if (ferror(f)) ok = 0;
    if (fclose(f)) ok = 0;
    if (ok && mbedtls_sha256_finish_ret(&sha, result)) ok = 0;
    mbedtls_sha256_free(&sha);
    if (length) *length = total;
    return ok;
}

static int hex_decode(const char *text, unsigned char out[32])
{
    unsigned i;
    if (strlen(text) != 64) return 0;
    for (i = 0; i < 32; ++i) {
        char a = text[i*2], b = text[i*2+1];
        int x = isdigit((unsigned char)a) ? a-'0' : a>='a'&&a<='f' ? a-'a'+10 : -1;
        int y = isdigit((unsigned char)b) ? b-'0' : b>='a'&&b<='f' ? b-'a'+10 : -1;
        if (x < 0 || y < 0) return 0;
        out[i] = (unsigned char)(x*16+y);
    }
    return 1;
}

static unsigned le16(const unsigned char *p) { return p[0] | (unsigned)p[1]<<8; }
static unsigned le32(const unsigned char *p) { return le16(p) | le16(p+2)<<16; }
static int read_exact(FILE *f, void *out, size_t length) { return fread(out, 1, length, f) == length; }

static int read_ready(const char *root)
{
    char path[ROOT_LIMIT + PATH_LIMIT + 32], line[96], *end;
    FILE *f;
    unsigned long size;
    if (!full(root, "b360-update/ready.txt", path, sizeof(path))) return 0;
    f = fopen(path, "rb"); if (!f) return 0;
    if (!fgets(line, sizeof(line), f) || strcmp(line, "B360READY1\n") ||
        !fgets(version, sizeof(version), f) ||
        !fgets(line, sizeof(line), f)) { fclose(f); return 0; }
    version[strcspn(version, "\r\n")] = 0;
    size = strtoul(line, &end, 10);
    if (end == line || (*end != '\n' && *end != '\r') || !size || size > LIMIT_PACKAGE ||
        !fgets(package_sha, sizeof(package_sha), f)) { fclose(f); return 0; }
    package_size = (unsigned)size;
    package_sha[strcspn(package_sha, "\r\n")] = 0;
    fclose(f);
    { unsigned char digest[32]; return version[0] && hex_decode(package_sha, digest); }
}

static int stage_package(const char *root, B360UpdateProgress progress, void *opaque)
{
    char archive_path[ROOT_LIMIT + PATH_LIMIT + 32], target[ROOT_LIMIT + PATH_LIMIT + 32];
    unsigned char h[43], actual[32], expected[32];
    FILE *in = NULL, *out = NULL;
    unsigned i, j, length, count, total = 0;
    size_t n;
    mbedtls_sha256_context sha;
    if (!full(root, "b360-update/package.b360", archive_path, sizeof(archive_path)) ||
        !hash_file(archive_path, actual, &length) || length != package_size ||
        !hex_decode(package_sha, expected) || memcmp(actual, expected, 32)) return 0;
    in = fopen(archive_path, "rb"); if (!in) return 0;
    if (!read_exact(in, h, 11) || memcmp(h, "B360UPD1", 8) ||
        h[8] == 0 || h[8] >= sizeof(version)) goto bad;
    count = le16(h+9);
    if (count < 5 || count > LIMIT_FILES || !read_exact(in, buffer, h[8])) goto bad;
    buffer[h[8]] = 0;
    if (strcmp(buffer, version)) goto bad;
    entry_count = count;
    for (i = 0; i < count; ++i) {
        Entry *e = &entries[i];
        unsigned char header[38];
        if (!read_exact(in, header, 38)) goto bad;
        n = le16(header); e->size = le32(header+2);
        memcpy(e->sha, header+6, 32);
        if (!n || n > PATH_LIMIT || !e->size || e->size > LIMIT_FILE ||
            e->size > 512U*1024U*1024U-total || !read_exact(in, e->path, n)) goto bad;
        e->path[n] = 0; total += e->size;
        if (!path_ok(e->path)) goto bad;
        for (j = 0; j < i; ++j) {
            const unsigned char *a = (const unsigned char *)e->path;
            const unsigned char *b = (const unsigned char *)entries[j].path;
            while (*a && *b && tolower(*a) == tolower(*b)) { ++a; ++b; }
            if (!*a && !*b) goto bad;
        }
        { char relative[PATH_LIMIT + 32];
          snprintf(relative, sizeof(relative), "b360-update/stage/%s", e->path);
          if (!full(root, relative, target, sizeof(target)) || !parents(target)) goto bad;
        }
        out = fopen(target, "wb"); if (!out) goto bad;
        mbedtls_sha256_init(&sha);
        if (mbedtls_sha256_starts_ret(&sha, 0)) goto bad;
        for (j = 0; j < e->size; j += (unsigned)n) {
            n = e->size - j; if (n > sizeof(buffer)) n = sizeof(buffer);
            if (!read_exact(in, buffer, n) || fwrite(buffer, 1, n, out) != n ||
                mbedtls_sha256_update_ret(&sha, (unsigned char *)buffer, n)) goto bad;
        }
        if (fflush(out)) { fclose(out); out = NULL; goto bad; }
        if (fclose(out)) { out = NULL; goto bad; }
        out = NULL;
        if (mbedtls_sha256_finish_ret(&sha, actual) || memcmp(actual, e->sha, 32)) goto bad;
        mbedtls_sha256_free(&sha);
        if (strlen(e->path) > 4 && !strcmp(e->path+strlen(e->path)-4, ".xex")) {
            FILE *x = fopen(target, "rb");
            if (!x || fread(h, 1, 4, x) != 4 || memcmp(h, "XEX2", 4)) {
                if (x) fclose(x); goto bad;
            }
            fclose(x);
        }
        if (progress) progress("VERIFYING FILES",i+1,count,opaque);
    }
    if (fread(h, 1, 1, in) != 0) goto bad;
    fclose(in);
    { unsigned required = 0, resource = 0;
      for (i = 0; i < count; ++i) {
          if (!strcmp(entries[i].path,"system/Browser360-Menu.xex")) required |= 1;
          else if (!strcmp(entries[i].path,"system/Browser360-Engine.xex")) required |= 2;
          else if (!strcmp(entries[i].path,"system/Browser360-Updater.xex")) required |= 4;
          else if (!strcmp(entries[i].path,"blocklist.txt")) required |= 8;
          else resource++;
      }
      return required == 15 && resource > 0;
    }
bad:
    if (out) fclose(out);
    if (in) fclose(in);
    return 0;
}

static int journal_path(const char *root, const char *name, char *out, size_t cap)
{ return full(root, name, out, cap); }

static int backup_and_journal(const char *root, B360UpdateProgress progress, void *opaque)
{
    char source[ROOT_LIMIT+PATH_LIMIT+32], target[ROOT_LIMIT+PATH_LIMIT+32];
    char journal[ROOT_LIMIT+PATH_LIMIT+32], temporary[ROOT_LIMIT+PATH_LIMIT+32];
    FILE *f; unsigned i;
    if (!journal_path(root,"b360-update/transaction.txt",journal,sizeof(journal)) ||
        !journal_path(root,"b360-update/transaction.part",temporary,sizeof(temporary))) return 0;
    for (i = 0; i < entry_count; ++i) {
        char relative[PATH_LIMIT+32];
        if (!full(root, entries[i].path, source, sizeof(source))) return 0;
        entries[i].existed = is_file(source);
        if (entries[i].existed) {
            snprintf(relative, sizeof(relative), "b360-update/backup/%s", entries[i].path);
            if (!full(root, relative, target, sizeof(target)) || !copy_file(source,target)) return 0;
        }
        if (progress) progress("BACKING UP",i+1,entry_count,opaque);
    }
    if (!parents(temporary) || !(f = fopen(temporary,"wb"))) return 0;
    if (fprintf(f,"B360TXN1\n%u\n",entry_count) < 0) { fclose(f); return 0; }
    for (i = 0; i < entry_count; ++i)
        if (fprintf(f,"%d %s\n",entries[i].existed,entries[i].path) < 0) { fclose(f); return 0; }
    if (fflush(f)) { fclose(f); return 0; }
    if (fclose(f)) return 0;
    remove(journal);
    return rename(temporary,journal) == 0;
}

static int load_journal(const char *root)
{
    char path[ROOT_LIMIT+PATH_LIMIT+32], line[PATH_LIMIT+16], *end;
    FILE *f; unsigned i, j; unsigned long count;
    if (!journal_path(root,"b360-update/transaction.txt",path,sizeof(path))) return 0;
    f=fopen(path,"rb"); if (!f) return 0;
    if (!fgets(line,sizeof(line),f) || strcmp(line,"B360TXN1\n") ||
        !fgets(line,sizeof(line),f)) { fclose(f); return 0; }
    count=strtoul(line,&end,10);
    if (end==line || (*end!='\n'&&*end!='\r') || count<5 || count>LIMIT_FILES) { fclose(f); return 0; }
    entry_count=(unsigned)count;
    for (i=0;i<entry_count;++i) {
        size_t len;
        if (!fgets(line,sizeof(line),f) || (line[0]!='0'&&line[0]!='1') || line[1]!=' ') { fclose(f); return 0; }
        entries[i].existed=line[0]=='1';
        len=strcspn(line+2,"\r\n");
        if (!len || len>PATH_LIMIT) { fclose(f); return 0; }
        memcpy(entries[i].path,line+2,len); entries[i].path[len]=0;
        if (!path_ok(entries[i].path)) { fclose(f); return 0; }
        for (j=0;j<i;++j) if (!strcmp(entries[i].path,entries[j].path)) { fclose(f); return 0; }
    }
    fclose(f); return 1;
}

static void clear_markers(const char *root)
{
    char path[ROOT_LIMIT+PATH_LIMIT+32];
    const char *names[]={"b360-update/ready.txt","b360-update/transaction.txt","b360-update/commit.txt"};
    unsigned i;
    for (i=0;i<3;++i) if (full(root,names[i],path,sizeof(path))) remove(path);
}

int b360_recover_update(const char *root, char *status, size_t capacity,
                        B360UpdateProgress progress, void *opaque)
{
    char transaction[ROOT_LIMIT+PATH_LIMIT+32], committed[ROOT_LIMIT+PATH_LIMIT+32];
    char from[ROOT_LIMIT+PATH_LIMIT+32], to[ROOT_LIMIT+PATH_LIMIT+32];
    unsigned i;
    if (!journal_path(root,"b360-update/transaction.txt",transaction,sizeof(transaction)) ||
        !journal_path(root,"b360-update/commit.txt",committed,sizeof(committed)))
        return fail(status,capacity,"INVALID INSTALL LOCATION");
    if (!is_file(transaction)) return 1;
    if (is_file(committed)) {
        char marker[12]={0}; FILE *f=fopen(committed,"rb");
        int valid=f && fread(marker,1,10,f)==10 && !memcmp(marker,"B360DONE1\n",10);
        if (f) fclose(f);
        if (valid) { clear_markers(root); return 1; }
    }
    if (!load_journal(root)) return fail(status,capacity,"RECOVERY JOURNAL IS DAMAGED");
    for (i=0;i<entry_count;++i) {
        char backup[PATH_LIMIT+32];
        if (!full(root,entries[i].path,to,sizeof(to))) return fail(status,capacity,"RECOVERY PATH ERROR");
        if (entries[i].existed) {
            snprintf(backup,sizeof(backup),"b360-update/backup/%s",entries[i].path);
            if (!full(root,backup,from,sizeof(from)) || !copy_file(from,to))
                return fail(status,capacity,"COULD NOT RESTORE OLD VERSION");
        } else if (remove(to) && is_file(to)) return fail(status,capacity,"COULD NOT REMOVE NEW FILE");
        if (progress) progress("RESTORING OLD VERSION",i+1,entry_count,opaque);
    }
    clear_markers(root);
    return fail(status,capacity,"PREVIOUS UPDATE ROLLED BACK");
}

int b360_apply_update(const char *root, char *status, size_t capacity,
                      B360UpdateProgress progress, void *opaque)
{
    char from[ROOT_LIMIT+PATH_LIMIT+32], to[ROOT_LIMIT+PATH_LIMIT+32];
    char commit[ROOT_LIMIT+PATH_LIMIT+32];
    char commit_part[ROOT_LIMIT+PATH_LIMIT+32];
    unsigned i;
    if (journal_path(root,"b360-update/commit.txt",commit,sizeof(commit)) && is_file(commit)) {
        if (!b360_recover_update(root,status,capacity,progress,opaque)) return 0;
        fail(status,capacity,"UPDATE INSTALLED; RESTARTING");
        return 1;
    }
    if (!b360_recover_update(root,status,capacity,progress,opaque)) return 0;
    if (!read_ready(root)) return fail(status,capacity,"UPDATE REQUEST IS INVALID");
    if (progress) progress("CHECKING PACKAGE",0,1,opaque);
    if (!stage_package(root,progress,opaque)) return fail(status,capacity,"UPDATE PACKAGE FAILED VERIFICATION");
    if (!backup_and_journal(root,progress,opaque)) return fail(status,capacity,"COULD NOT BACK UP OLD VERSION");
    for (i=0;i<entry_count;++i) {
        char relative[PATH_LIMIT+32];
        snprintf(relative,sizeof(relative),"b360-update/stage/%s",entries[i].path);
        if (!full(root,relative,from,sizeof(from)) ||
            !full(root,entries[i].path,to,sizeof(to)) ||
            !copy_file(from,to)) {
            b360_recover_update(root,status,capacity,progress,opaque);
            return fail(status,capacity,"INSTALL FAILED; OLD VERSION RESTORED");
        }
        if (progress) progress("INSTALLING FILES",i+1,entry_count,opaque);
    }
    if (!journal_path(root,"b360-update/commit.txt",commit,sizeof(commit)) ||
        !journal_path(root,"b360-update/commit.part",commit_part,sizeof(commit_part)))
        return fail(status,capacity,"INSTALL MARKER ERROR");
    { FILE *f=fopen(commit_part,"wb");
      if (!f || fwrite("B360DONE1\n",1,10,f)!=10 || fflush(f)) {
          if (f) fclose(f);
          b360_recover_update(root,status,capacity,progress,opaque);
          return fail(status,capacity,"INSTALL NOT COMMITTED; RESTORED");
      }
      if (fclose(f) || rename(commit_part,commit)) {
          b360_recover_update(root,status,capacity,progress,opaque);
          return fail(status,capacity,"INSTALL COMMIT FAILED; RESTORED");
      }
    }
    clear_markers(root);
    fail(status,capacity,"UPDATE INSTALLED; RESTARTING");
    return 1;
}
