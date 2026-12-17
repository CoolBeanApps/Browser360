#include "updates.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void)
{
    const char *digest="sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    char json[2048]; B360Release r;
    snprintf(json,sizeof(json),"[{\"tag_name\":\"v0.1.0-dev.4\",\"draft\":false,"
        "\"assets\":[{\"name\":\"Browser360-v0.1.0-dev.4-Xbox360.b360\","
        "\"state\":\"uploaded\",\"size\":10000,\"digest\":\"%s\"}]},"
        "{\"tag_name\":\"v0.1.0-dev.5\",\"draft\":true,\"assets\":[]}]",digest);
    assert(b360_updates_find_release(json,"0.1.0-dev.3",&r)==1);
    assert(!strcmp(r.version,"0.1.0-dev.4") && r.size==10000);
    assert(b360_updates_find_release(json,"0.1.0-dev.4",&r)==0);
    assert(b360_updates_find_release("[{\"tag_name\":\"v0.1.0-dev.5\",\"draft\":false,\"assets\":[]}]",
                                     "0.1.0-dev.3",&r)==0);
    assert(b360_updates_find_release("[{\"tag_name\":\"v0.1.0-dev.4\",\"draft\":false,\"body\":\"broken\\\"}",
                                     "0.1.0-dev.3",&r)==-1);
    puts("PASS: release asset selection, draft rejection, and malformed JSON");
    return 0;
}
