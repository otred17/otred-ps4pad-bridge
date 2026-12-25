#include "klog_util.h"
#include <assert.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <stdio.h>
static int make_pipe(const char *s){
    int fd[2];assert(pipe(fd)==0);assert(write(fd[1],s,strlen(s))==(ssize_t)strlen(s));close(fd[1]);return fd[0];
}
int main(void){
    uint64_t id=0;
    int fd=make_pipe("#LOGIN MGR# SCE_MBUS_EVENT_DEVICE_ADDED [DeviceId:0x440301][type:1][subType:1]\n#LOGIN MGR# SCE_MBUS_EVENT_DEVICE_ADDED [DeviceId:0x50030d][type:1][subType:2]\n");
    assert(opad_klog_wait_device_id(fd,&id,40,NULL)==0&&id==0x50030d);close(fd);
    fd=make_pipe("#LOGIN MGR# SCE_MBUS_EVENT_DEVICE_ADDED [DeviceId:0x445301][type:1][subType:22]\n");id=0;
    assert(opad_klog_wait_device_id(fd,&id,40,NULL)!=0);close(fd);
    fd=make_pipe("#LOGIN MGR# DEVICE_OWNER_CHANGED [DeviceId:0x440301][UserId:0x10000000]\n#LOGIN MGR# DEVICE_OWNER_CHANGED [DeviceId:0x50030d][UserId:0x10000000]\n");
    OpadOwnerWatch watch={0};assert(opad_klog_watch_owner(fd,0x50030d,&watch,NULL)==1);close(fd);
    puts("Klog strict device and owner regression: PASS");return 0;
}