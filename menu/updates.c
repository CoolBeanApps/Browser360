#include "updates.h"
#include "https.h"
#include "report.h"
#include "json.h"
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

static B360Json release_json;

static int valid_digest(const char *text)
{
    unsigned i;
    if (strlen(text)!=71 || strncmp(text,"sha256:",7)) return 0;
    for (i=7;i<71;++i)
        if (!((text[i]>='0'&&text[i]<='9') || (text[i]>='a'&&text[i]<='f'))) return 0;
    return 1;
}

int b360_updates_find_release(const char *json, const char *installed, B360Release *out)
{
    Version current, best, candidate;
    int row, found=0;
    if (!json || !out || !parse_version(installed,&current) ||
        !b360_json_parse(&release_json,json) || release_json.tokens[0].type!='[') return -1;
    memset(out,0,sizeof(*out));
    for (row=1;row<release_json.tokens[0].next;row=release_json.tokens[row].next) {
        int tag_token, assets, asset;
        char tag[48], name[110], expected[110], digest[80];
        unsigned size;
        B360Release release;
        if (release_json.tokens[row].type!='{' ||
            !b360_json_is(&release_json,json,b360_json_key(&release_json,json,row,"draft"),"false")) continue;
        tag_token=b360_json_key(&release_json,json,row,"tag_name");
        if (!b360_json_string(&release_json,json,tag_token,tag,sizeof(tag)) || tag[0]!='v' ||
            !parse_version(tag,&candidate) || compare_version(&candidate,&current)<=0 ||
            (found && compare_version(&candidate,&best)<=0)) continue;
        assets=b360_json_key(&release_json,json,row,"assets");
        if (assets<0 || release_json.tokens[assets].type!='[') continue;
        snprintf(expected,sizeof(expected),"Browser360-%s-Xbox360.b360",tag);
        for (asset=assets+1;asset<release_json.tokens[assets].next;
             asset=release_json.tokens[asset].next) {
            int state;
            if (release_json.tokens[asset].type!='{') continue;
            state=b360_json_key(&release_json,json,asset,"state");
            if (!b360_json_string(&release_json,json,state,name,sizeof(name)) ||
                strcmp(name,"uploaded")) continue;
            if (!b360_json_string(&release_json,json,b360_json_key(&release_json,json,asset,"name"),name,sizeof(name)) ||
                strcmp(name,expected)) continue;
            if (!b360_json_string(&release_json,json,b360_json_key(&release_json,json,asset,"digest"),digest,sizeof(digest)) ||
                !valid_digest(digest) ||
                !b360_json_number(&release_json,json,b360_json_key(&release_json,json,asset,"size"),&size) ||
                !size || size>256U*1024U*1024U) continue;
            memset(&release,0,sizeof(release));
            strcpy(release.version,tag+1); strcpy(release.tag,tag);
            strcpy(release.sha256,digest+7); release.size=size;
            snprintf(release.url,sizeof(release.url),
                "https://github.com/CoolBeanApps/Browser360/releases/download/%s/%s",tag,expected);
            *out=release; best=candidate; found=1;
            break;
        }
    }
    return found;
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

int b360_updates_check(B360Release *release, char *status, size_t capacity)
{
#ifdef MENU_PREVIEW
    (void)release;
    snprintf(status, capacity, "PREVIEW ONLY - NO GITHUB REQUEST");
    return -1;
#else
    static B360HttpResponse response;
    unsigned page;
    int found=0;
    if (!release) return -1;
    memset(release,0,sizeof(*release));
    /* GitHub's list can place a newly published branch release after older
       releases. Scan every page, rather than assuming the first is newest. */
    for (page=1;page<=20;++page) {
        char path[128];
        B360Release candidate;
        int newer, row, count=0;
        snprintf(path,sizeof(path),
            "/repos/CoolBeanApps/Browser360/releases?per_page=5&page=%u",page);
        if (!b360_https_request("api.github.com", path, "GET", NULL, 0, &response)) {
            snprintf(status, capacity, "%s", response.error);
            return -1;
        }
        if (response.status != 200) {
            snprintf(status, capacity, "GITHUB CHECK FAILED (HTTP %d)", response.status);
            return -1;
        }
        newer = b360_updates_find_release(response.body,
            found ? release->version : B360_VERSION, &candidate);
        if (newer < 0) goto invalid;
        if (newer) { *release=candidate; found=1; }
        for (row=1;row<release_json.tokens[0].next;
             row=release_json.tokens[row].next) ++count;
        if (count<5) break;
    }
    if (page>20) {
        snprintf(status, capacity, "TOO MANY GITHUB RELEASES");
        return -1;
    }
    if (!found) {
        snprintf(status, capacity, "NO NEWER PUBLIC RELEASE");
        return 0;
    }
    snprintf(status, capacity, "AVAILABLE: %s", release->tag);
    return 1;
invalid:
    snprintf(status, capacity, "INVALID GITHUB RELEASE RESPONSE");
    return -1;
#endif
}
