#include "updates.h"
#include "https.h"
#include "report.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "compat.h"

typedef struct {
    unsigned major, minor, patch, suffix_number;
    int stage; /* dev=0, rc=1, stable=2 */
} Version;

static int number(const char **text, unsigned *value)
{
    unsigned n = 0;
    const char *p = *text;
    if (!isdigit((unsigned char)*p)) return 0;
    do {
        unsigned digit = (unsigned)(*p++ - '0');
        if (n > (1000000U - digit) / 10) return 0;
        n = n * 10 + digit;
    } while (isdigit((unsigned char)*p));
    *text = p;
    *value = n;
    return 1;
}

static int parse_version(const char *text, Version *v)
{
    const char *p = text;
    memset(v, 0, sizeof(*v));
    if (*p == 'v') ++p;
    if (!number(&p, &v->major) || *p++ != '.' ||
        !number(&p, &v->minor) || *p++ != '.' ||
        !number(&p, &v->patch)) return 0;
    if (!*p) { v->stage = 2; return 1; }
    if (strncmp(p, "-dev.", 5) == 0) { v->stage = 0; p += 5; }
    else if (strncmp(p, "-rc.", 4) == 0) { v->stage = 1; p += 4; }
    else return 0;
    return number(&p, &v->suffix_number) && !*p;
}

static int compare_version(const Version *a, const Version *b)
{
    if (a->major != b->major) return a->major > b->major ? 1 : -1;
    if (a->minor != b->minor) return a->minor > b->minor ? 1 : -1;
    if (a->patch != b->patch) return a->patch > b->patch ? 1 : -1;
    if (a->stage != b->stage) return a->stage > b->stage ? 1 : -1;
    if (a->suffix_number != b->suffix_number)
        return a->suffix_number > b->suffix_number ? 1 : -1;
    return 0;
}

int b360_updates_find_newer(const char *json, const char *installed,
                            char *version, size_t capacity)
{
    const char *cursor = json;
    Version current, best, candidate;
    int found = 0, scanned = 0;
    if (!json || !installed || !version || !capacity ||
        !parse_version(installed, &current)) return -1;
    version[0] = 0;
    while ((cursor = strstr(cursor, "\"tag_name\"")) != NULL && scanned++ < 10) {
        const char *end;
        char tag[48];
        size_t length;
        cursor += sizeof("\"tag_name\"") - 1;
        cursor = strchr(cursor, ':');
        if (!cursor || !(cursor = strchr(cursor, '"'))) return -1;
        ++cursor;
        end = strchr(cursor, '"');
        if (!end) return -1;
        length = (size_t)(end - cursor);
        if (length && length < sizeof(tag)) {
            memcpy(tag, cursor, length);
            tag[length] = 0;
            if (parse_version(tag, &candidate) &&
                compare_version(&candidate, &current) > 0 &&
                (!found || compare_version(&candidate, &best) > 0)) {
                if (length >= capacity) return -1;
                memcpy(version, tag, length + 1);
                best = candidate;
                found = 1;
            }
        }
        cursor = end + 1;
    }
    return found;
}

int b360_updates_check(char *status, size_t capacity)
{
#ifdef MENU_PREVIEW
    snprintf(status, capacity, "PREVIEW ONLY - NO GITHUB REQUEST");
    return 0;
#else
    B360HttpResponse response;
    char version[48];
    int newer;
    if (!b360_https_request("api.github.com",
        "/repos/CoolBeanApps/Browser360/releases?per_page=5", "GET", NULL, 0,
        &response)) {
        snprintf(status, capacity, "%s", response.error);
        return 0;
    }
    if (response.status != 200) {
        snprintf(status, capacity, "GITHUB CHECK FAILED (HTTP %d)", response.status);
        return 0;
    }
    newer = b360_updates_find_newer(response.body, B360_VERSION, version, sizeof(version));
    if (newer < 0) goto invalid;
    if (!newer) {
        snprintf(status, capacity, "NO NEWER PUBLIC RELEASE");
        return 1;
    }
    /* A release needs validated asset metadata and a separate installer before
       it can be offered for installation. Never label a URL as an update. */
    snprintf(status, capacity, "NEW RELEASE: %s", version);
    return 1;
invalid:
    snprintf(status, capacity, "INVALID GITHUB RELEASE RESPONSE");
    return 0;
#endif
}
