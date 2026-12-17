#ifndef BROWSER360_REPORT_H
#define BROWSER360_REPORT_H

#include <stddef.h>
#include <stdint.h>

#define B360_VERSION "0.1.0-dev.15"

typedef struct {
    char id[33];
    char date[11];
    char phone_url[256];
    char upload_url[256];
    uint8_t qr[3918]; /* qrcodegen_BUFFER_LEN_FOR_VERSION(40) */
    int qr_size;
} B360Report;

/* The ID is created on each visit to Report a Bug, never reused across reports. */
int b360_report_new(B360Report *report);
int b360_report_build(B360Report *report, const unsigned char random[16],
                      unsigned year, unsigned month, unsigned day);
int b360_report_text(const B360Report *report, char *out, size_t capacity);
int b360_report_upload(const B360Report *report, char *status, size_t capacity);

#endif
