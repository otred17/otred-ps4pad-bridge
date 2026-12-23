#ifndef OPAD_KLOG_UTIL_H
#define OPAD_KLOG_UTIL_H
#include <stdint.h>

void opad_klog_drain(int fd);
int  opad_klog_wait_device_id(int fd, uint64_t *out_id, int timeout_ms,
                              void (*file_log)(const char *line));
#endif
