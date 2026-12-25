#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stdint.h>
#include <time.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>
#include <ps4/kernel.h>
#include <ps4/klog.h>
#include "klog_util.h"

#ifndef RTLD_NOW
#define RTLD_NOW 2
#endif
#ifndef RTLD_GLOBAL
#define RTLD_GLOBAL 0x100
#endif

#define OPAD_PORT        4265
#define OPAD_MAGIC       0x4441504Fu
#define OPAD_VERSION     1u
#define OPAD_INPUT_MASK  0x0011FFFFu
#define OPAD_AUTHID_VDA  0x3800000000010003L
#define OPAD_VDA_TYPE    3
#define OPAD_LOG_DIR     "/data/otred_ps4pad"
#define OPAD_LOG_PATH    OPAD_LOG_DIR "/payload.log"
#define OPAD_LOCK_PATH   OPAD_LOG_DIR "/instance.lock"

/* Resolve the real foreground account at runtime; never guess a user ID. */
#define OPAD_BUILD       "2.0-direct-user"

extern int32_t sceUserServiceInitialize(void *params);
extern int32_t sceUserServiceGetInitialUser(int32_t *userId);
extern int32_t sceUserServiceGetForegroundUser(int32_t *userId) __attribute__((weak));
extern int32_t scePadInit(void);
extern int32_t scePadSetProcessPrivilege(int32_t privilege);
extern int32_t scePadVirtualDeviceAddDevice(void *param, int32_t deviceType);
extern int32_t scePadVirtualDeviceDeleteDevice(int32_t handle);
extern int32_t scePadVirtualDeviceInsertData(int32_t handle, const void *data);
extern int sceKernelSendNotificationRequest(int u0, void *req, size_t sz, int u1);

typedef struct { int32_t size, userId, pad[6]; } OpadVdaParam;
typedef struct { uint16_t x, y; uint8_t finger, pad[3]; } ScePadTouch;
typedef struct { uint8_t fingers, pad1[3]; uint32_t pad2; ScePadTouch touch[2]; } ScePadTouchData;
typedef struct {
    uint32_t buttons;
    uint8_t lx, ly, rx, ry, l2, r2;
    uint16_t padding;
    float quat[4], accel[3], gyro[3];
    ScePadTouchData touchData;
    uint8_t connected, align[3];
    uint64_t timestamp;
    uint8_t ext[16], count, unknown[15];
} ScePadData;
typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint8_t  version, flags;
    uint16_t seq;
    uint32_t buttons;
    uint8_t  lx, ly, rx, ry, l2, r2;
    uint16_t reserved;
} OpadPacket;
typedef struct { char _unk[45]; char message[3075]; } NotifyReq;

_Static_assert(sizeof(ScePadData) == 120, "ScePadData must be 120 bytes");
_Static_assert(sizeof(OpadPacket) == 20, "OpadPacket must be 20 bytes");

static int g_log_fd = -1, g_lock_fd = -1, g_creds_saved = 0;
static pid_t g_pid;
static uint64_t g_saved_authid, g_stamp;
static uint8_t g_saved_caps[16], g_count;

static void file_only_line(const char *s) {
    if (g_log_fd >= 0) { (void)write(g_log_fd, s, strlen(s)); (void)write(g_log_fd, "\n", 1); }
}

static void opad_log(const char *fmt, ...) {
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n >= (int)sizeof(msg)) n = (int)sizeof(msg) - 1;
    klog_printf("[opad] %s", msg);
    if (g_log_fd >= 0) { (void)write(g_log_fd, msg, (size_t)n); (void)fsync(g_log_fd); }
}

static void opad_notify(const char *msg) {
    NotifyReq r;
    memset(&r, 0, sizeof(r));
    snprintf(r.message, sizeof(r.message), "%s", msg);
    sceKernelSendNotificationRequest(0, &r, sizeof(r), 0);
}

static int raise_creds(pid_t pid) {
    uint8_t caps[16];
    g_pid = pid;
    g_saved_authid = kernel_get_ucred_authid(pid);
    g_creds_saved = (kernel_get_ucred_caps(pid, g_saved_caps) == 0) && (g_saved_authid != 0);
    if (!g_creds_saved) return -1;
    memset(caps, 0xff, sizeof(caps));
    if (kernel_set_ucred_authid(pid, OPAD_AUTHID_VDA) != 0) return -1;
    if (kernel_set_ucred_caps(pid, caps) != 0) return -1;
    return 0;
}

static void restore_creds(void) {
    if (!g_creds_saved) return;
    (void)kernel_set_ucred_authid(g_pid, g_saved_authid);
    (void)kernel_set_ucred_caps(g_pid, g_saved_caps);
}

static void pad_neutral(ScePadData *d) {
    memset(d, 0, sizeof(*d));
    d->lx = d->ly = d->rx = d->ry = 128;
    d->quat[3] = 1.0f;
    d->connected = 1;
}

static uint64_t now_us(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec*1000000u+(uint64_t)ts.tv_nsec/1000u;
}
static int32_t pad_insert(int32_t handle, const ScePadData *d) {
    ScePadData s = *d;
    uint64_t t=now_us();
    if (t<=g_stamp) t=g_stamp+1;
    g_stamp=t;
    s.timestamp=g_stamp;
    s.count = ++g_count;
    return scePadVirtualDeviceInsertData(handle, &s);
}

static int mbus_load(void) {
    static const char *p[] = {
        "/system/common/lib/libSceMbus.sprx", "/system/common/lib/libSceMbus",
        "libSceMbus.sprx", "libSceMbus"
    };
    for (size_t i = 0; i < 4; i++) {
        void *h = dlopen(p[i], RTLD_NOW | RTLD_GLOBAL);
        opad_log("dlopen(%s) = %p\n", p[i], h);
        if (h) return 0;
    }
    return -1;
}

static int32_t resolve_active_user(void) {
    int32_t id=-1, ret=-1;
    if (sceUserServiceGetForegroundUser) {
        ret=sceUserServiceGetForegroundUser(&id);
        opad_log("GetForegroundUser ret=0x%08x id=0x%08x\n",(uint32_t)ret,(uint32_t)id);
        if(ret==0 && id>=0x10000000 && id<0x20000000) return id;
    }
    id=-1;ret=sceUserServiceGetInitialUser(&id);
    opad_log("GetInitialUser ret=0x%08x id=0x%08x\n",(uint32_t)ret,(uint32_t)id);
    if(ret==0 && id>=0x10000000 && id<0x20000000) return id;
    return -1;
}
static int run_udp_loop(int32_t handle,int *kfd,uint64_t device_id) {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) { opad_log("socket failed errno=%d\n", errno); return -1; }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(OPAD_PORT);
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        opad_log("bind(:%d) failed errno=%d\n", OPAD_PORT, errno);
        close(fd); return -1;
    }

    ScePadData cur;
    pad_neutral(&cur);
    int32_t initial=pad_insert(handle,&cur);
    opad_log("initial InsertData=0x%08x\n",(uint32_t)initial);
    if(initial<0){close(fd);return -1;}
    opad_notify("otred_ps4pad 2.0: listening UDP 4265");
    opad_log("listening UDP %d handle=0x%08x\n",OPAD_PORT,(uint32_t)handle);

    uint64_t received=0,nonneutral=0,accepted=0,rejected=0,bad=0,last_rx=0,reported=0;
    uint64_t started=now_us(),next_report=started+3000000u;
    int errs=0, reported_input=0, neutralized=1, stop=0;
    OpadOwnerWatch watch={0};
    while(!stop) {
        fd_set rfds; FD_ZERO(&rfds);FD_SET(fd,&rfds);
        struct timeval tv={0,16000};
        int r=select(fd+1,&rfds,NULL,NULL,&tv);
        uint64_t t=now_us();
        if(r<0&&errno!=EINTR){opad_log("select failed errno=%d\n",errno);break;}
        if(r>0&&FD_ISSET(fd,&rfds)){
            OpadPacket pkt;
            ssize_t n=recvfrom(fd,&pkt,sizeof(pkt),0,NULL,NULL);
            if(n==(ssize_t)sizeof(pkt)&&pkt.magic==OPAD_MAGIC&&pkt.version==OPAD_VERSION){
                received++;last_rx=t;neutralized=0;
                if(received==1)opad_log("RX first OPAD seq=%u bytes=%d\n",pkt.seq,(int)n);
                if(pkt.flags&1u){opad_log("stop flag received\n");stop=1;break;}
                pad_neutral(&cur);
                if(!(pkt.flags&2u)){
                    cur.buttons=pkt.buttons&OPAD_INPUT_MASK;
                    cur.lx=pkt.lx;cur.ly=pkt.ly;cur.rx=pkt.rx;cur.ry=pkt.ry;cur.l2=pkt.l2;cur.r2=pkt.r2;
                }
                if(cur.buttons||cur.lx!=128||cur.ly!=128||cur.rx!=128||cur.ry!=128||cur.l2||cur.r2){
                    nonneutral++;
                    if(!reported_input){reported_input=1;opad_log("RX first active input buttons=0x%08x seq=%u\n",cur.buttons,pkt.seq);}
                }
            }else if(n>=0){bad++;if(bad==1)opad_log("RX invalid packet size=%d\n",(int)n);}
        }
        if(last_rx&&t-last_rx>=700000u&&!neutralized){pad_neutral(&cur);neutralized=1;}
        int32_t ir=pad_insert(handle,&cur);
        if(ir<0){rejected++;if(errs++<5)opad_log("InsertData error=0x%08x\n",(uint32_t)ir);}
        else accepted++;
        if(*kfd>=0){
            if(opad_klog_watch_owner(*kfd,device_id,&watch,file_only_line)||t-started>20000000u){
                close(*kfd);*kfd=-1;
            }
        }
        if(t>=next_report){
            if(received!=reported||next_report==started+3000000u){
                opad_log("RX=%llu active=%llu invalid=%llu insert_ok=%llu insert_error=%llu\n",
                   (unsigned long long)received,(unsigned long long)nonneutral,(unsigned long long)bad,
                   (unsigned long long)accepted,(unsigned long long)rejected);reported=received;
            }
            next_report=t+5000000u;
        }
    }
    pad_neutral(&cur);(void)pad_insert(handle,&cur);close(fd);return 0;
}

int main(void) {
    int rc = 1, kfd = -1;
    int32_t handle = -1;
    uint64_t dev_id = 0;

    (void)mkdir("/data", 0777);
    (void)mkdir(OPAD_LOG_DIR, 0777);
    g_lock_fd = open(OPAD_LOCK_PATH, O_WRONLY | O_CREAT, 0666);
    if (g_lock_fd < 0 || flock(g_lock_fd, LOCK_EX | LOCK_NB) != 0) {
        if (g_lock_fd >= 0) close(g_lock_fd);
        opad_notify("otred_ps4pad: already running");
        return 1;
    }
    g_log_fd = open(OPAD_LOG_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    opad_log("start build=%s pid=%d fw=0x%08x\n",OPAD_BUILD,(int)getpid(),kernel_get_fw_version());

    if (raise_creds(getpid()) != 0) { opad_notify("otred_ps4pad: cred error"); goto out; }
    int32_t us=sceUserServiceInitialize(NULL);
    opad_log("UserServiceInitialize=0x%08x\n",(uint32_t)us);
    int32_t active_user=resolve_active_user();
    if(active_user<0){opad_notify("OTRED: log in to a PS4 user first");opad_log("no valid signed-in user\n");goto out;}
    if (mbus_load() != 0) { opad_notify("otred_ps4pad: libSceMbus missing"); goto out; }
    int32_t pad_init=scePadInit();opad_log("scePadInit=0x%08x\n",(uint32_t)pad_init);
    if(pad_init!=0){opad_notify("otred_ps4pad: scePadInit failed");goto out;}
    int32_t priv=scePadSetProcessPrivilege(1);opad_log("SetProcessPrivilege = 0x%08x\n",(uint32_t)priv);
    if(priv!=0){opad_notify("OTRED: pad permission failed");goto out;}

    kfd = open("/dev/klog", O_RDONLY | O_NONBLOCK);
    if (kfd < 0) {
        opad_log("open(/dev/klog) errno=%d\n", errno);
        opad_notify("otred_ps4pad: klog busy");
        goto out;
    }
    opad_klog_drain(kfd);

    OpadVdaParam vp;
    memset(&vp, 0, sizeof(vp));
    vp.size = (int32_t)sizeof(vp);
    vp.userId = active_user;
    for (int i = 0; i < 6; i++) vp.pad[i] = (int32_t)0xdeadbeef;
    int32_t add_ret = scePadVirtualDeviceAddDevice(&vp, OPAD_VDA_TYPE);
    opad_log("AddDevice(active user=0x%08x) = 0x%08x\n",(uint32_t)vp.userId,(uint32_t)add_ret);

    if (opad_klog_wait_device_id(kfd, &dev_id, 3000, file_only_line) != 0) {
        opad_log("no DeviceId in klog\n");
        opad_notify("otred_ps4pad: no DeviceId");
        goto out;
    }
    handle = (int32_t)(dev_id & 0xffffffffu);
    opad_log("captured devId=0x%llx handle=0x%08x\n",
             (unsigned long long)dev_id, (uint32_t)handle);

    rc = run_udp_loop(handle,&kfd,dev_id);

out:
    if (handle >= 0) {
        int32_t dr = scePadVirtualDeviceDeleteDevice(handle);
        opad_log("DeleteDevice(0x%08x) = 0x%08x\n", (uint32_t)handle, (uint32_t)dr);
    }
    if (kfd >= 0) close(kfd);
    restore_creds();
    if (g_log_fd >= 0) close(g_log_fd);
    if (g_lock_fd >= 0) close(g_lock_fd);
    return rc;
}
