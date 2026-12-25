#include "klog_util.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static uint64_t parse_hex_after(const char *s, const char *key) {
    const char *p = strstr(s, key);
    if (!p) return 0;
    p += strlen(key);
    while (*p == ' ' || *p == '\t' || *p == ':' || *p == '=') p++;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) p += 2;
    if (!isxdigit((unsigned char)*p)) return 0;
    uint64_t v = 0;
    while (isxdigit((unsigned char)*p)) {
        char c = *p++;
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (uint64_t)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (uint64_t)(10 + c - 'a');
        else if (c >= 'A' && c <= 'F') v |= (uint64_t)(10 + c - 'A');
    }
    return v;
}

static uint64_t parse_device_id(const char *s) {
    uint64_t id = parse_hex_after(s, "DeviceId");
    if (!id) id = parse_hex_after(s, "DeviceID");
    if (!id) id = parse_hex_after(s, "deviceId");
    if (!id) id = parse_hex_after(s, "deviceID");
    return id;
}


static int is_ps4_vda_line(const char *s) {
    if(!strstr(s,"DEVICE_ADDED")) return 0;
    /* 13.04 console's actual login-manager event: [type:1][subType:2].
     * Do not accept arbitrary ADD events or DualSense physical nodes. */
    return (strstr(s,"subType:2]")||strstr(s,"subType=2]")) &&
           (strstr(s,"type:1]")||strstr(s,"type:4]")||strstr(s,"type=1]")||strstr(s,"type=4]"));
}

void opad_klog_drain(int fd) {
    if (fd < 0) return;
    char tmp[512];
    while (read(fd, tmp, sizeof(tmp)) > 0) {}
}

int opad_klog_wait_device_id(int fd, uint64_t *out_id, int timeout_ms,
                             void (*file_log)(const char *line)) {
    if (fd < 0 || !out_id) return -1;
    char buf[512], line[1024];
    size_t len = 0;
    int loops = timeout_ms / 20, logged = 0;
    if (loops < 1) loops = 1;

    for (int l = 0; l < loops; l++) {
        ssize_t n = read(fd, buf, sizeof(buf));
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) { usleep(20000); continue; }
            return -1;
        }
        if (n == 0) { usleep(20000); continue; }

        for (ssize_t i = 0; i < n; i++) {
            char c = buf[i];
            if (c == '\r') continue;
            if (c == '\n' || len + 1 >= sizeof(line)) {
                line[len] = 0;
                if (len && strstr(line, "[opad]") == NULL) {
                    if (file_log && logged < 40 &&
                        (strstr(line, "DeviceId") || strstr(line, "DeviceID") ||
                         strstr(line, "MBUS") || strstr(line, "mbus") ||
                         strstr(line, "REMOTEPLAY") || strstr(line, "VDA"))) {
                        file_log(line);
                        logged++;
                    }
                    uint64_t id = parse_device_id(line);
                    if (id && is_ps4_vda_line(line)) { *out_id = id; return 0; }
                }
                len = 0;
                continue;
            }
            line[len++] = c;
        }
    }
    return -1;
}

/* Only inspect the exact device we created, never adopt/delete another input device. */
int opad_klog_watch_owner(int fd,uint64_t id,OpadOwnerWatch *watch,void (*file_log)(const char *line)){
    char buf[512];
    for(int k=0;k<4;k++){
        ssize_t n=read(fd,buf,sizeof(buf));if(n<=0)break;
        for(ssize_t i=0;i<n;i++){
            char c=buf[i];if(c=='\r')continue;
            if(c=='\n'||watch->len+1>=sizeof(watch->line)){
                watch->line[watch->len]=0;
                if(strstr(watch->line,"DEVICE_OWNER_CHANGED")&&parse_device_id(watch->line)==id){
                    if(file_log)file_log(watch->line);
                    watch->len=0;return 1;
                }
                watch->len=0;continue;
            }
            watch->line[watch->len++]=c;
        }
    }
    return 0;
}
