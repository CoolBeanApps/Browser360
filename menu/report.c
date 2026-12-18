#include "report.h"
#include "qrcodegen.h"
#include "https.h"
#include <stdio.h>
#include <string.h>
#include "compat.h"

#ifndef MENU_PREVIEW
#include <xtl.h>
#endif

int b360_report_build(B360Report *report, const unsigned char random[16],
                      unsigned year, unsigned month, unsigned day)
{
    static const char hex[] = "0123456789abcdef";
    uint8_t temp[qrcodegen_BUFFER_LEN_FOR_VERSION(10)];
    unsigned i;
    int n;
    if (!report || !random || year < 2020 || year > 2099 ||
        month < 1 || month > 12 || day < 1 || day > 31) return 0;
    memset(report, 0, sizeof(*report));
    for (i = 0; i < 16; ++i) {
        report->id[2*i] = hex[random[i] >> 4];
        report->id[2*i+1] = hex[random[i] & 15];
    }
    snprintf(report->date, sizeof(report->date), "%04u-%02u-%02u", year, month, day);
    /* These aliases are accepted by the deployed v2 intake and make attribution explicit. */
    n = snprintf(report->phone_url, sizeof(report->phone_url),
        "https://coolbeanapps.lol/bug-report/?utm_application=Browser360"
        "&utm_version=%s&utm_date=%s&utm_id=%s",
        B360_VERSION, report->date, report->id);
    if (n < 0 || n >= (int)sizeof(report->phone_url)) return 0;
    n = snprintf(report->upload_url, sizeof(report->upload_url),
        "https://coolbeanapps.lol/api/bug-reports/%s/upload.txt"
        "?application=Browser360&version=%s&date=%s",
        report->id, B360_VERSION, report->date);
    if (n < 0 || n >= (int)sizeof(report->upload_url)) return 0;
    if (!qrcodegen_encodeText(report->phone_url, temp, report->qr,
                              qrcodegen_Ecc_MEDIUM, 1, 10,
                              qrcodegen_Mask_AUTO, true)) return 0;
    report->qr_size = qrcodegen_getSize(report->qr);
    return 1;
}

int b360_report_new(B360Report *report)
{
#ifdef MENU_PREVIEW
    static const unsigned char example[16] = {
        0x48,0x72,0xc1,0x2d,0x69,0x0e,0x49,0x38,
        0x94,0x25,0x08,0xa1,0x37,0x1b,0x1d,0x60
    };
    return b360_report_build(report, example, 2026, 12, 17);
#else
    unsigned char random[16];
    SYSTEMTIME utc;
    if (XNetRandom(random, sizeof(random)) != 0) return 0;
    GetSystemTime(&utc);
    return b360_report_build(report, random, utc.wYear, utc.wMonth, utc.wDay);
#endif
}

int b360_report_text(const B360Report *report, char *out, size_t capacity)
{
    int n;
    if (!report || !out || !report->qr_size) return 0;
    /* No URL history, cookies, user files, or private network addresses. */
    n = snprintf(out, capacity,
        "Browser360 diagnostic report\n"
        "Application: Browser360\nVersion: %s\nDate (UTC): %s\n"
        "Report ID: %s\nMenu: startup shell\n"
        "Browser engine: internal system/Browser360-Engine.xex\n",
        B360_VERSION, report->date, report->id);
    return n > 0 && (size_t)n < capacity;
}

int b360_report_upload(const B360Report *report, char *status, size_t capacity)
{
#ifdef MENU_PREVIEW
    (void)report;
    snprintf(status, capacity, "PREVIEW ONLY - NO REPORT SENT");
    return 0;
#else
    char diagnostics[1024];
    B360HttpResponse response;
    const char *path;
    char expected[64];
    memset(&response, 0, sizeof(response));
    if (!report || !b360_report_text(report, diagnostics, sizeof(diagnostics))) {
        snprintf(status, capacity, "INVALID REPORT");
        return 0;
    }
    path = strstr(report->upload_url, "/api/bug-reports/");
    if (!path || !b360_https_request("coolbeanapps.lol", path, "PUT",
                                    diagnostics, strlen(diagnostics), &response)) {
        snprintf(status, capacity, "%s", response.error[0] ? response.error : "NETWORK ERROR");
        return 0;
    }
    snprintf(expected, sizeof(expected), "\"reportId\":\"%s\"", report->id);
    if ((response.status != 200 && response.status != 201) ||
        !strstr(response.body, expected) ||
        !strstr(response.body, "\"txtSaved\":true")) {
        snprintf(status, capacity, "UPLOAD FAILED (HTTP %d)", response.status);
        return 0;
    }
    snprintf(status, capacity, "DIAGNOSTICS SENT - FINISH REPORT ON PHONE");
    return 1;
#endif
}
