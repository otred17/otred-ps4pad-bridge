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

static int is_add_line(const char *s) {
    return strstr(s, "DEVICE_ADDED") != NULL ||
           strstr(s, "eventId=1 ADD") != NULL ||
           strstr(s, " ADD,") != NULL ||
           strstr(s, " ADD") != NULL;
}

static int is_ps4_vda_line(const char *s) {
    int tag = strstr(s, "REMOTEPLAY") != NULL ||
              strstr(s, "type:4") != NULL || strstr(s, "type=4") != NULL ||
              strstr(s, "subType:2") != NULL || strstr(s, "subType=2") != NULL ||
              strstr(s, "DUALSENSE") != NULL || strstr(s, "DualSense") != NULL;
    return is_add_line(s) && tag;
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
    uint64_t weak = 0;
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
                    if (id && is_add_line(line) && !weak) weak = id;
                }
                len = 0;
                continue;
            }
            line[len++] = c;
        }
    }
    if (weak) { *out_id = weak; return 0; }
    return -1;
}
