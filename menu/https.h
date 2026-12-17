#ifndef B360_HTTPS_H
#define B360_HTTPS_H

#include <stddef.h>

/* Bounded HTTPS request. No redirects, no cookies, no ambient credentials. */
typedef struct {
    int status;
    size_t length;
    char body[65536];
    char error[96];
} B360HttpResponse;

int b360_https_request(const char *host, const char *path, const char *method,
                       const char *body, size_t body_length,
                       B360HttpResponse *response);

#endif
