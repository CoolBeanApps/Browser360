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

typedef void (*B360Progress)(unsigned received, unsigned total, void *opaque);
/* Follows only HTTPS GitHub asset redirects, streams to a new local file,
   and rejects any size or SHA-256 mismatch. Removes the file on failure. */
int b360_https_download(const char *url, const char *file, unsigned expected_size,
                        const char *expected_sha, B360Progress progress,
                        void *opaque, char *error, size_t error_capacity);

#endif
