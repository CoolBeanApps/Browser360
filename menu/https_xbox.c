#include "https.h"
#include "report.h"
#include <xtl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "compat.h"
#include "vendor/mbedtls/include/mbedtls/ssl.h"
#include "vendor/mbedtls/include/mbedtls/entropy.h"
#include "vendor/mbedtls/include/mbedtls/ctr_drbg.h"
#include "vendor/mbedtls/include/mbedtls/x509_crt.h"
#include "vendor/mbedtls/include/mbedtls/error.h"
#include "vendor/mbedtls/include/mbedtls/sha256.h"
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
    DWORD timeout = 30000;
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

static int allowed_host(const char *host)
{
    size_t n = strlen(host);
    const char suffix[] = ".githubusercontent.com";
    return !strcmp(host,"github.com") || !strcmp(host,"api.github.com") ||
           (n > sizeof(suffix)-1 && !strcmp(host+n-(sizeof(suffix)-1),suffix));
}

static int split_url(const char *url, char *host, size_t host_cap,
                     char *path, size_t path_cap)
{
    const char *start, *slash;
    size_t n;
    if (strncmp(url,"https://",8)) return 0;
    start=url+8; slash=strchr(start,'/');
    if (!slash || (n=(size_t)(slash-start))==0 || n>=host_cap ||
        strlen(slash)>=path_cap) return 0;
    memcpy(host,start,n); host[n]=0;
    strcpy(path,slash);
    return allowed_host(host) && !strchr(host,'@') && !strchr(host,':') &&
           !strchr(path,'\r') && !strchr(path,'\n');
}

static int header_value(const char *header, const char *key, char *out, size_t cap)
{
    const char *p=header, *line;
    size_t n=strlen(key), i, length;
    while ((line=strstr(p,"\r\n"))!=NULL && line>p) {
        if ((size_t)(line-p)>n && p[n]==':') {
            for (i=0;i<n;++i) if (tolower((unsigned char)p[i])!=tolower((unsigned char)key[i])) break;
            if (i==n) {
                p+=n+1;
                while (p<line && (*p==' ' || *p=='\t')) ++p;
                length=(size_t)(line-p);
                if (!length || length>=cap) return 0;
                memcpy(out,p,length); out[length]=0;
                return 1;
            }
        }
        p=line+2;
    }
    return 0;
}

static int tls_read_some(mbedtls_ssl_context *tls, unsigned char *out, size_t cap)
{
    int n=mbedtls_ssl_read(tls,out,cap);
    if (n==MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) return 0;
    return n;
}

static int tls_exact(mbedtls_ssl_context *tls, unsigned char *out, unsigned n)
{
    unsigned at=0;
    while (at<n) { int got=tls_read_some(tls,out+at,n-at); if (got<=0) return 0; at+=(unsigned)got; }
    return 1;
}

static int tls_line(mbedtls_ssl_context *tls, char *out, unsigned cap)
{
    unsigned n=0; unsigned char c;
    while (n+1<cap) {
        if (!tls_exact(tls,&c,1)) return 0;
        out[n++]=(char)c;
        if (n>=2 && out[n-2]=='\r' && out[n-1]=='\n') { out[n-2]=0; return 1; }
    }
    return 0;
}

static int decode_sha(const char *hex, unsigned char bytes[32])
{
    unsigned i;
    if (strlen(hex)!=64) return 0;
    for (i=0;i<32;++i) {
        unsigned a=(unsigned char)hex[2*i], b=(unsigned char)hex[2*i+1];
        a=a>='0'&&a<='9'?a-'0':a>='a'&&a<='f'?a-'a'+10:99;
        b=b>='0'&&b<='9'?b-'0':b>='a'&&b<='f'?b-'a'+10:99;
        if (a>15 || b>15) return 0;
        bytes[i]=(unsigned char)((a<<4)|b);
    }
    return 1;
}

static int save_bytes(FILE *file, mbedtls_sha256_context *hash,
                      const unsigned char *data, unsigned length,
                      unsigned *total, unsigned expected,
                      B360Progress progress, void *opaque)
{
    if (length>expected-*total || fwrite(data,1,length,file)!=length ||
        mbedtls_sha256_update_ret(hash,data,length)) return 0;
    *total+=length;
    if (progress) progress(*total,expected,opaque);
    return 1;
}

int b360_https_download(const char *url, const char *file, unsigned expected_size,
                        const char *expected_sha, B360Progress progress,
                        void *opaque, char *error, size_t error_capacity)
{
    static char address[4200], host[128], path[4096], header[8192];
    static unsigned char data[32768];
    XNetStartupParams network;
    WSADATA wsa;
    SYSTEMTIME utc;
    mbedtls_sha256_context hash;
    unsigned char expected[32], actual[32];
    unsigned total=0, redirects, attempt, i;
    FILE *output=NULL;
    int success=0;
    if (!error || !error_capacity) return 0;
    snprintf(error,error_capacity,"DOWNLOAD FAILED");
    if (!url || strlen(url)>=sizeof(address) || !file || !expected_size ||
        expected_size>256U*1024U*1024U || !decode_sha(expected_sha,expected)) return 0;
    strcpy(address,url);
    GetSystemTime(&utc);
    if (utc.wYear<2025 || utc.wYear>2099) {
        snprintf(error,error_capacity,"SET XBOX CLOCK FOR HTTPS"); return 0;
    }
    memset(&network,0,sizeof(network));
    network.cfgSizeOfStruct=sizeof(network); network.cfgFlags=XNET_STARTUP_BYPASS_SECURITY;
    if (XNetStartup(&network)!=0 || WSAStartup(MAKEWORD(2,2),&wsa)!=0) {
        snprintf(error,error_capacity,"NETWORK UNAVAILABLE"); return 0;
    }
    output=fopen(file,"wb");
    if (!output) { snprintf(error,error_capacity,"CANNOT WRITE UPDATE FILE"); return 0; }
    mbedtls_sha256_init(&hash);
    if (mbedtls_sha256_starts_ret(&hash,0)) goto finish;
    /* A release asset can stall partway through on a console connection.
       Keep the verified prefix and request the remaining bytes again. */
    for (attempt=0;attempt<4 && !success;++attempt) for (redirects=0;redirects<5;++redirects) {
        SOCKET socket_fd=INVALID_SOCKET;
        mbedtls_entropy_context entropy;
        mbedtls_ctr_drbg_context rng;
        mbedtls_x509_crt roots;
        mbedtls_ssl_config config;
        mbedtls_ssl_context tls;
        char value[4200], request[4700], range[48];
        int n, code=0, ret, redirect=0, done=0, retry=1;
        unsigned used=0;
        if (redirects==0) strcpy(address,url);
        if (!split_url(address,host,sizeof(host),path,sizeof(path))) {
            snprintf(error,error_capacity,"INVALID GITHUB ASSET URL"); goto finish;
        }
        if (!connect_host(host,&socket_fd)) {
            snprintf(error,error_capacity,"GITHUB ASSET CONNECTION FAILED"); break;
        }
        mbedtls_entropy_init(&entropy); mbedtls_ctr_drbg_init(&rng);
        mbedtls_x509_crt_init(&roots); mbedtls_ssl_config_init(&config); mbedtls_ssl_init(&tls);
        ret=mbedtls_ctr_drbg_seed(&rng,mbedtls_entropy_func,&entropy,
                                  (const unsigned char *)"Browser360Update",16);
        if (!ret) ret=mbedtls_x509_crt_parse(&roots,(const unsigned char *)g_caPem,sizeof(g_caPem));
        if (ret>=0) ret=mbedtls_ssl_config_defaults(&config,MBEDTLS_SSL_IS_CLIENT,
                                  MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT);
        if (!ret) {
            mbedtls_ssl_conf_authmode(&config,MBEDTLS_SSL_VERIFY_REQUIRED);
            mbedtls_ssl_conf_ca_chain(&config,&roots,NULL);
            mbedtls_ssl_conf_rng(&config,mbedtls_ctr_drbg_random,&rng);
            mbedtls_ssl_conf_min_version(&config,MBEDTLS_SSL_MAJOR_VERSION_3,MBEDTLS_SSL_MINOR_VERSION_3);
            ret=mbedtls_ssl_setup(&tls,&config);
        }
        if (!ret) ret=mbedtls_ssl_set_hostname(&tls,host);
        if (!ret) {
            mbedtls_ssl_set_bio(&tls,(void *)(UINT_PTR)socket_fd,tls_send,tls_recv,NULL);
            ret=mbedtls_ssl_handshake(&tls);
        }
        if (ret || mbedtls_ssl_get_verify_result(&tls)) {
            snprintf(error,error_capacity,"GITHUB TLS CHECK FAILED"); goto close_tls;
        }
        if (total) snprintf(range,sizeof(range),"Range: bytes=%u-\r\n",total);
        else range[0]=0;
        n=snprintf(request,sizeof(request),"GET %s HTTP/1.1\r\nHost: %s\r\n"
            "User-Agent: Browser360/%s\r\nAccept: application/octet-stream\r\n"
            "Accept-Encoding: identity\r\n%sConnection: close\r\n\r\n",path,host,B360_VERSION,range);
        if (n<0 || n>=(int)sizeof(request)) goto close_tls;
        for (i=0;i<(unsigned)n;) {
            ret=mbedtls_ssl_write(&tls,(const unsigned char *)request+i,n-i);
            if (ret<=0) goto close_tls;
            i+=(unsigned)ret;
        }
        while (used+1<sizeof(header)) {
            if (!tls_exact(&tls,(unsigned char *)header+used,1)) goto close_tls;
            used++;
            if (used>=4 && !memcmp(header+used-4,"\r\n\r\n",4)) break;
        }
        if (used+1==sizeof(header)) { snprintf(error,error_capacity,"GITHUB HEADERS TOO LARGE"); goto close_tls; }
        header[used]=0;
        if (strncmp(header,"HTTP/1.",7) || header[8]!=' ' ||
            !isdigit((unsigned char)header[9]) || !isdigit((unsigned char)header[10]) ||
            !isdigit((unsigned char)header[11])) goto close_tls;
        code=(header[9]-'0')*100+(header[10]-'0')*10+(header[11]-'0');
        if (code==301 || code==302 || code==303 || code==307 || code==308) {
            if (!header_value(header,"Location",value,sizeof(value))) goto close_tls;
            if (value[0]=='/') {
                if (strlen(host)+strlen(value)+9>=sizeof(address)) goto close_tls;
                snprintf(address,sizeof(address),"https://%s%s",host,value);
            } else { if (strlen(value)>=sizeof(address)) goto close_tls; strcpy(address,value); }
            if (!split_url(address,host,sizeof(host),path,sizeof(path))) goto close_tls;
            redirect=1;
        } else if (code==200 || code==206) {
            int chunked=header_value(header,"Transfer-Encoding",value,sizeof(value)) &&
                        !strcmp(value,"chunked");
            if (total) {
                unsigned first,last,whole;
                char extra;
                if (code!=206 || !header_value(header,"Content-Range",value,sizeof(value)) ||
                    sscanf(value,"bytes %u-%u/%u%c",&first,&last,&whole,&extra)!=3 ||
                    first!=total || last!=expected_size-1 || whole!=expected_size) {
                    retry=0;
                    snprintf(error,error_capacity,"GITHUB DID NOT RESUME DOWNLOAD");
                    goto close_tls;
                }
            } else if (code!=200) {
                retry=0;
                snprintf(error,error_capacity,"UNEXPECTED GITHUB RANGE RESPONSE");
                goto close_tls;
            }
            if (header_value(header,"Content-Length",value,sizeof(value))) {
                char *end; unsigned long size=strtoul(value,&end,10);
                if (*end || size!=expected_size-total) {
                    retry=0;
                    snprintf(error,error_capacity,"UPDATE SIZE DOES NOT MATCH GITHUB"); goto close_tls;
                }
            } else if (!chunked) goto close_tls;
            if (chunked) {
                for (;;) {
                    unsigned long length; char *end;
                    if (!tls_line(&tls,value,128)) goto close_tls;
                    length=strtoul(value,&end,16);
                    if (end==value || (*end && *end!=';') || length>expected_size-total) goto close_tls;
                    if (!length) break;
                    while (length) {
                        unsigned take=length>sizeof(data)?sizeof(data):(unsigned)length;
                        if (!tls_exact(&tls,data,take) ||
                            !save_bytes(output,&hash,data,take,&total,expected_size,progress,opaque)) goto close_tls;
                        length-=take;
                    }
                    if (!tls_exact(&tls,data,2) || data[0]!='\r' || data[1]!='\n') goto close_tls;
                }
            } else while (total<expected_size) {
                unsigned take=expected_size-total;
                if (take>sizeof(data)) take=sizeof(data);
                if (!tls_exact(&tls,data,take) ||
                    !save_bytes(output,&hash,data,take,&total,expected_size,progress,opaque)) goto close_tls;
            }
            done=1;
        } else {
            retry=0;
            snprintf(error,error_capacity,"GITHUB DOWNLOAD HTTP %d",code);
        }
close_tls:
        if (ferror(output)) {
            retry=0;
            snprintf(error,error_capacity,"USB WRITE FAILED; CHECK FREE SPACE");
        }
        mbedtls_ssl_close_notify(&tls);
        mbedtls_ssl_free(&tls); mbedtls_ssl_config_free(&config);
        mbedtls_x509_crt_free(&roots); mbedtls_ctr_drbg_free(&rng); mbedtls_entropy_free(&entropy);
        closesocket(socket_fd);
        if (redirect) continue;
        if (done) {
            if (fflush(output)) {
                retry=0;
                snprintf(error,error_capacity,"USB WRITE FAILED; CHECK FREE SPACE");
            } else if (total==expected_size && !mbedtls_sha256_finish_ret(&hash,actual) &&
                       !memcmp(actual,expected,32)) success=1;
            else {
                retry=0;
                snprintf(error,error_capacity,"UPDATE CHECKSUM FAILED");
            }
        }
        if (!retry) attempt=4;
        break;
    }
    if (!success && attempt>=4 && !strcmp(error,"DOWNLOAD FAILED"))
        snprintf(error,error_capacity,"DOWNLOAD INTERRUPTED AFTER 4 TRIES");
finish:
    mbedtls_sha256_free(&hash);
    if (output && fclose(output)) success=0;
    if (!success) remove(file);
    return success;
}
