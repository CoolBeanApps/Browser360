#include "core.h"
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv)
{
    char status[128] = {0};
    int ok;
    if (argc != 3 || (strcmp(argv[1], "apply") && strcmp(argv[1], "recover"))) return 2;
    ok = !strcmp(argv[1], "apply") ? b360_apply_update(argv[2], status, sizeof(status), NULL, NULL) :
                                      b360_recover_update(argv[2], status, sizeof(status), NULL, NULL);
    puts(status);
    return ok ? 0 : 1;
}
