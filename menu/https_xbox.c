#include "https.h"
#include "report.h"
#include <xtl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compat.h"
#include "vendor/mbedtls/include/mbedtls/ssl.h"
#include "vendor/mbedtls/include/mbedtls/entropy.h"
#include "vendor/mbedtls/include/mbedtls/ctr_drbg.h"
#include "vendor/mbedtls/include/mbedtls/x509_crt.h"
#include "vendor/mbedtls/include/mbedtls/error.h"
#include "vendor/x360https/CaCerts.inc"

#define SO_XBOX_INSECURE 0x5801

int mbedtls_hardware_poll(void *data, unsigned char *output, size_t length, size_t *written)
{
    (void)data;
    if (XNetRandom(output, (UINT)length) != 0) return -1;
    *written = length;
    return 0;
}

static int tls_send(void *opaque, const unsigned char *data, size_t length)
{
    int count = send((SOCKET)(UINT_PTR)opaque, (const char *)data, (int)length, 0);
    return count < 0 ? -1 : count;
}

static int tls_recv(void *opaque, unsigned char *data, size_t length)
{
    int count = recv((SOCKET)(UINT_PTR)opaque, (char *)data, (int)length, 0);
    return count < 0 ? -1 : count;
}

static int connect_host(const char *host, SOCKET *result)
{
    XNDNS *dns = NULL;
    struct sockaddr_in address;
    SOCKET socket_fd;
    BOOL yes = TRUE;
    DWORD timeout = 12000;
    int i;
    if (XNetDnsLookup(host, NULL, &dns) != 0 || !dns) return 0;
    for (i = 0; i < 100 && dns->iStatus == WSAEINPROGRESS; ++i) Sleep(50);
    if (dns->iStatus != 0 || dns->cina == 0) {
        XNetDnsRelease(dns);
        return 0;
    }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(443);
    address.sin_addr = dns->aina[0];
    XNetDnsRelease(dns);
    socket_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_fd == INVALID_SOCKET) return 0;
    setsockopt(socket_fd, SOL_SOCKET, SO_XBOX_INSECURE, (const char *)&yes, sizeof(yes));
    setsockopt(socket_fd, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout, sizeof(timeout));
    setsockopt(socket_fd, SOL_SOCKET, SO_SNDTIMEO, (const char *)&timeout, sizeof(timeout));
    if (connect(socket_fd, (struct sockaddr *)&address, sizeof(address)) != 0) {
        closesocket(socket_fd);
        return 0;
    }
    *result = socket_fd;
    return 1;
}

static int dechunk(char *body, size_t *length)
{
    size_t read_at = 0, write_at = 0, end;
    while (read_at < *length) {
        char *line = strstr(body + read_at, "\r\n");
        char *tail;
        unsigned long chunk;
        if (!line || (size_t)(line - body) - read_at > 16) return 0;
        chunk = strtoul(body + read_at, &tail, 16);
        if (tail != line && *tail != ';') return 0;
        read_at = (size_t)(line - body) + 2;
        if (!chunk) { *length = write_at; body[write_at] = 0; return 1; }
        end = read_at + chunk;
        if (end + 2 > *length || body[end] != '\r' || body[end+1] != '\n') return 0;
        memmove(body + write_at, body + read_at, chunk);
        write_at += chunk;
        read_at = end + 2;
    }
    return 0;
}

int b360_https_request(const char *host, const char *path, const char *method,
                       const char *body, size_t body_length, B360HttpResponse *response)
{
    XNetStartupParams network;
    WSADATA wsa;
    SOCKET socket_fd = INVALID_SOCKET;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context rng;
    mbedtls_x509_crt roots;
    mbedtls_ssl_config config;
    mbedtls_ssl_context tls;
    char header[768];
    char *split;
    size_t count = 0, sent = 0, header_size;
    int n, success = 0, ret;
    SYSTEMTIME utc;
    if (!response) return 0;
    memset(response, 0, sizeof(*response));
    strcpy(response->error, "HTTPS request failed");
    if (!host || !path || path[0] != '/' || !method ||
        strlen(host) > 100 || strlen(path) > 400 || body_length > 65536 ||
        (body_length && !body)) return 0;
    GetSystemTime(&utc);
    if (utc.wYear < 2025 || utc.wYear > 2099) {
        strcpy(response->error, "Set the Xbox clock for HTTPS");
        return 0;
    }
    memset(&network, 0, sizeof(network));
    network.cfgSizeOfStruct = sizeof(network);
    network.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;
    if (XNetStartup(&network) != 0 || WSAStartup(MAKEWORD(2,2), &wsa) != 0) {
        strcpy(response->error, "Xbox network is unavailable");
        return 0;
    }
    if (!connect_host(host, &socket_fd)) {
        strcpy(response->error, "Could not connect to server");
        return 0;
    }
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&rng);
    mbedtls_x509_crt_init(&roots);
    mbedtls_ssl_config_init(&config);
    mbedtls_ssl_init(&tls);
    ret = mbedtls_ctr_drbg_seed(&rng, mbedtls_entropy_func, &entropy,
                                (const unsigned char *)"Browser360", 10);
    if (ret == 0) ret = mbedtls_x509_crt_parse(&roots,
                    (const unsigned char *)g_caPem, sizeof(g_caPem));
    if (ret >= 0) ret = mbedtls_ssl_config_defaults(&config, MBEDTLS_SSL_IS_CLIENT,
                                      MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
    if (ret == 0) {
        mbedtls_ssl_conf_authmode(&config, MBEDTLS_SSL_VERIFY_REQUIRED);
        mbedtls_ssl_conf_ca_chain(&config, &roots, NULL);
        mbedtls_ssl_conf_rng(&config, mbedtls_ctr_drbg_random, &rng);
        mbedtls_ssl_conf_min_version(&config, MBEDTLS_SSL_MAJOR_VERSION_3, MBEDTLS_SSL_MINOR_VERSION_3);
        ret = mbedtls_ssl_setup(&tls, &config);
    }
    if (ret == 0) ret = mbedtls_ssl_set_hostname(&tls, host);
    if (ret == 0) {
        mbedtls_ssl_set_bio(&tls, (void *)(UINT_PTR)socket_fd, tls_send, tls_recv, NULL);
        ret = mbedtls_ssl_handshake(&tls);
    }
    if (ret != 0 || mbedtls_ssl_get_verify_result(&tls) != 0) {
        strcpy(response->error, "TLS certificate check failed");
        goto cleanup;
    }
    n = snprintf(header, sizeof(header), "%s %s HTTP/1.1\r\nHost: %s\r\n"
        "User-Agent: Browser360/%s\r\nAccept: application/json\r\n"
        "Accept-Encoding: identity\r\nConnection: close\r\n"
        "Content-Type: text/plain; charset=utf-8\r\nContent-Length: %u\r\n\r\n",
        method, path, host, B360_VERSION, (unsigned)body_length);
    if (n <= 0 || n >= (int)sizeof(header)) goto cleanup;
    header_size = (size_t)n;
    while (sent < header_size) {
        ret = mbedtls_ssl_write(&tls, (const unsigned char *)header + sent, header_size - sent);
        if (ret <= 0) goto cleanup;
        sent += ret;
    }
    sent = 0;
    while (sent < body_length) {
        ret = mbedtls_ssl_write(&tls, (const unsigned char *)body + sent, body_length - sent);
        if (ret <= 0) goto cleanup;
        sent += ret;
    }
    while (count < sizeof(response->body) - 1) {
        ret = mbedtls_ssl_read(&tls, (unsigned char *)response->body + count,
                               sizeof(response->body) - 1 - count);
        if (ret == 0 || ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) break;
        if (ret < 0) goto cleanup;
        count += ret;
    }
    response->body[count] = 0;
    if (count == sizeof(response->body) - 1) {
        strcpy(response->error, "Server response too large");
        goto cleanup;
    }
    split = strstr(response->body, "\r\n\r\n");
    if (strncmp(response->body, "HTTP/1.", 7) != 0 || !split) goto cleanup;
    response->status = atoi(response->body + 9);
    header_size = (size_t)(split - response->body) + 4;
    response->length = count - header_size;
    if (strstr(response->body, "Transfer-Encoding: chunked") ||
        strstr(response->body, "transfer-encoding: chunked")) {
        memmove(response->body, response->body + header_size, response->length);
        response->body[response->length] = 0;
        if (!dechunk(response->body, &response->length)) goto cleanup;
    } else {
        memmove(response->body, response->body + header_size, response->length);
        response->body[response->length] = 0;
    }
    response->error[0] = 0;
    success = 1;
cleanup:
    mbedtls_ssl_close_notify(&tls);
    mbedtls_ssl_free(&tls);
    mbedtls_ssl_config_free(&config);
    mbedtls_x509_crt_free(&roots);
    mbedtls_ctr_drbg_free(&rng);
    mbedtls_entropy_free(&entropy);
    closesocket(socket_fd);
    return success;
}
