/* SPDX-License-Identifier: GPL-3.0-only
 * Script only USB completions and synthetic replies. Run the receiver's
 * RX loop, USBMUX, Lockdown framing, plist codec and Pair check together. */
#define _POSIX_C_SOURCE 200112L
#include <assert.h>
#include <errno.h>
#include <time.h>
#include <string.h>
#include <stdio.h>
#include "native/include/cp_lockdown.h"
#include "protocol/usbmux_codec.h"

static uint64_t ms;
static int sim_clock(clockid_t id,struct timespec *t)
{
    assert(id==CLOCK_MONOTONIC);
    t->tv_sec=ms/1000;t->tv_nsec=(ms%1000)*1000000;
    return 0;
}
#define clock_gettime sim_clock
#include "native/src/phone.c"
#undef clock_gettime

/* Host-only usbdi stand-ins. Use the observed QNX timeout number. */
typedef uint32_t _uint32;
#define USBD_URB_STATUS_MASK 0xff000000u
#define USBD_USB_STATUS_MASK 0x00ffffffu
#define USBD_STATUS_CMP 0x01000000u
#define USBD_STATUS_CMP_ERR 0x02000000u
#define USBD_STATUS_TIMEOUT 0x04000000u
#define URB_DIR_IN 1
#define URB_SHORT_XFER_OK 4
struct usbd_pipe { int dummy; };
struct usbd_urb { int dummy; };
#undef ETIMEDOUT
#define ETIMEDOUT 260
#include "qnx_bulk_wait.h"
struct cp_usb {
    struct {bulk_submit_fn io;bulk_status_fn status;
        int (*bulk)(struct usbd_urb *,_uint32,void *,_uint32);} a;
    struct bulk_wait rx_wait;
    struct usbd_urb *rx_urb;
    struct usbd_pipe *in;
    unsigned char *rx_data;
    uint64_t rx_started;
    unsigned rx_request,rx_packet,rx_completed,rx_slow;
};
static struct cp_usb usb;
static unsigned char dma[512],queue[4096],key[128];
static size_t queued;
static unsigned submissions,closes,pairs,idle_count;
static uint64_t pair_at,due,expires;
static void (*notify)(struct usbd_urb *,struct usbd_pipe *,void *);
static void *cookie;
static enum scenario { DELAYED,COMBINED,IDLE,DENIED,LOCKED,PENDING,BROKEN,
                       SILENT,NO_ACK,STALE_ACK,OTHER_TIMEOUT,MISMATCH,
                       FAILED,AT_DEADLINE,RESET } mode;

static int was_removed(void) {return 0;}
static uint64_t monotonic_ms(void) {return ms;}
static void complete(void)
{
    assert(notify);
    notify(usb.rx_urb,usb.in,cookie);
    notify=NULL;
}
static int advance(const struct timespec *t,struct timespec *unused)
{
    (void)unused;
    assert(t->tv_nsec==1000000L);
    ++ms;
    if (notify && (ms>=due || ms>=expires)) complete();
    return 0;
}
#define nanosleep advance
#include "rx.inc"
#undef nanosleep

static int setup(struct usbd_urb *u,_uint32 flags,void *buf,_uint32 n)
{
    assert(u==usb.rx_urb && flags==(URB_DIR_IN|URB_SHORT_XFER_OK));
    assert(n==512 && buf==dma);
    return 0;
}
static int submit(struct usbd_urb *u,struct usbd_pipe *pipe,
                  void (*cb)(struct usbd_urb *,struct usbd_pipe *,void *),
                  void *ctx,_uint32 timeout)
{
    assert(!notify && u==usb.rx_urb && pipe==usb.in);
    assert(timeout==2000);
    expires=ms+timeout;
    ++submissions;notify=cb;cookie=ctx;
    if (ms>=due) complete();
    return 0;
}
static int status(struct usbd_urb *u,_uint32 *s,_uint32 *n)
{
    assert(u==usb.rx_urb);
    *n=0;
    if (pairs && mode==BROKEN && ms>=due && ms>pair_at) {
        *s=USBD_STATUS_CMP_ERR|4u;
        return EIO;
    }
    if (!queued || ms<due) {
        ++idle_count;
        *s=USBD_STATUS_CMP_ERR|USBD_STATUS_TIMEOUT;
        return ETIMEDOUT;
    }
    *s=USBD_STATUS_CMP;
    *n=queued>512?512:(unsigned)queued;
    memcpy(dma,queue,*n);
    memmove(queue,queue+*n,queued-*n);
    queued-=*n;
    return 0;
}

static struct cp_plist record,response,request;
static uint32_t seq,ack;
static uint16_t source;
static void u32(unsigned char *p,uint32_t v)
{ p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v; }
static uint32_t read32(const unsigned char *p)
{ return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3]; }
static void frame(unsigned flags,int body)
{
    unsigned char tcp[2048]={0};
    size_t n=0;
    assert(!queued);
    tcp[0]=62078>>8;tcp[1]=62078&255;
    tcp[2]=source>>8;tcp[3]=source&255;
    u32(tcp+4,seq);u32(tcp+8,ack);
    tcp[12]=0x50;tcp[13]=flags;tcp[14]=0x40;
    if (body) {
        assert(!cp_plist_xml(&response,tcp+24,sizeof tcp-24,&n));
        u32(tcp+20,(uint32_t)n);n+=4;
    }
    queued=mmi_mux_encode(queue,sizeof queue,6,1,0,tcp,20+n);
    assert(queued);
    seq+=(uint32_t)n+!!(flags&2);
}
static void dict(struct cp_plist *p)
{
    cp_plist_init(p);
    assert(!cp_plist_add(p,-1,CP_P_DICT,NULL,0,0));
}
static void put(struct cp_plist *p,const char *name,const char *v)
{ assert(cp_plist_put(p,0,name,CP_P_STRING,v,strlen(v),0)>=0); }
static void data(struct cp_plist *p,const char *name)
{ assert(cp_plist_put(p,0,name,CP_P_DATA,key,sizeof key,0)>=0); }
int cp_usb_write(struct cp_usb *u,const unsigned char *buf,size_t n,uint32_t timeout)
{
    const unsigned char *tcp=buf+16,*op;
    size_t len;
    int id;
    assert(u==&usb && timeout==2000);
    if (!read32(buf)) {
        queued=mmi_mux_version(queue,sizeof queue);
        assert(queued==20);
        return 0;
    }
    if (read32(buf)==2) return 0;
    assert(read32(buf)==6 && n>=36);
    if (tcp[13]&2) {
        source=(uint16_t)(tcp[0]<<8|tcp[1]);
        ack=read32(tcp+4)+1;seq=100;
        frame(0x12,0);
        return 0;
    }
    if (n==36) return 0;
    ack=read32(tcp+4)+(uint32_t)n-36;
    assert(n>=40 && read32(tcp+20)==n-40);
    assert(!cp_plist_parse(&request,tcp+24,n-40));
    id=cp_plist_find(&request,0,"Request");
    op=cp_plist_bytes(&request,id,&len);
    assert(op);
    dict(&response);
    if (len==8 && !memcmp(op,"SetValue",8)) {
        put(&response,"Request","SetValue");
    } else if (len==8 && !memcmp(op,"GetValue",8)) {
        if (mode==OTHER_TIMEOUT) {due=UINT64_MAX;return 0;}
        put(&response,"Request","GetValue");
        if (mode==MISMATCH) key[0]++;
        data(&response,"Value");
    } else {
        assert(len==4 && !memcmp(op,"Pair",4) && !pairs);
        ++pairs;pair_at=ms;
        put(&response,"Request","Pair");
        if (mode==DENIED) put(&response,"Error","UserDeniedPairing");
        if (mode==LOCKED) put(&response,"Error","PasswordProtected");
        if (mode==PENDING) put(&response,"Error","PairingDialogResponsePending");
        if (mode==FAILED) put(&response,"Result","Failure");
        if (mode==DELAYED) put(&response,"Result","Success");
        if (mode==RESET) {frame(0x14,0);return 0;}
        if (mode==NO_ACK) {due=UINT64_MAX;return 0;}
        if (mode==STALE_ACK) --ack;
        if (mode==COMBINED || mode==STALE_ACK) {
            due=ms+12000;
            frame(0x10,1);
        } else {
            if (mode==IDLE) due=ms+4000;
            frame(0x10,0);
        }
        return 0;
    }
    frame(0x10,1);
    return 0;
}
static int scripted_status(struct usbd_urb *u,_uint32 *s,_uint32 *n)
{
    int rc=status(u,s,n);
    if (!pairs || queued || rc || mode==RESET) return rc;
    if (mode==SILENT || mode==STALE_ACK) due=UINT64_MAX;
    else if (mode!=COMBINED) {
        frame(0x10,1);
        due=pair_at+(mode==AT_DEADLINE?45000:12000);
    }
    return rc;
}
struct cp_usb *cp_usb_open(const struct cp_usb_info *i,char *err,size_t cap)
{
    static struct usbd_urb urb;
    static struct usbd_pipe pipe;
    (void)i;(void)err;(void)cap;
    memset(&usb,0,sizeof usb);
    usb.rx_data=dma;usb.rx_packet=512;usb.rx_urb=&urb;usb.in=&pipe;
    usb.a.bulk=setup;usb.a.io=submit;usb.a.status=scripted_status;
    return &usb;
}
void cp_usb_close(struct cp_usb *u)
{
    if (!u) return;
    assert(u==&usb && !closes++);
    if (notify) {
        complete();
        assert(!sem_trywait(&usb.rx_wait.done));
        usb.rx_wait.pending=0;
    }
    bulk_wait_release(&usb.rx_wait);
}
static void run(enum scenario which,int expected,uint64_t elapsed)
{
    struct cp_phone *p;
    int rc;
    ms=100;due=0;queued=0;closes=pairs=idle_count=submissions=0;mode=which;
    key[0]=0;
    p=cp_phone_open(NULL,NULL,0);
    assert(p);
    rc=cp_phone_pair_check_wait(p,&record,1,45000);
    if (rc!=expected || ms!=100+elapsed)
        fprintf(stderr,"scenario=%d rc=%d ms=%lu\n",which,rc,(unsigned long)ms);
    assert(rc==expected && ms==100+elapsed);
    assert(pairs==(unsigned)(which!=MISMATCH && which!=OTHER_TIMEOUT));
    if (which==COMBINED || which==DELAYED) assert(idle_count==5);
    if (which==IDLE) assert(idle_count==4);
    if (which==OTHER_TIMEOUT) assert(idle_count==2);
    assert(!cp_phone_close(p) && closes==1 && !notify);
}
int main(void)
{
    (void)bulk_transfer;
    dict(&record);
    put(&record,"HostID","test");put(&record,"SystemBUID","test");
    data(&record,"DevicePublicKey");data(&record,"DeviceCertificate");
    data(&record,"HostCertificate");data(&record,"RootCertificate");
    run(DELAYED,0,12000);
    run(COMBINED,0,12000);
    run(IDLE,0,12000);
    run(DENIED,CP_LD_DENIED,12000);
    run(LOCKED,CP_LD_LOCKED,12000);
    run(PENDING,CP_LD_PENDING,12000);
    run(BROKEN,MMI_LD_IO,12000);
    run(SILENT,MMI_LD_TIMEOUT,45000);
    run(NO_ACK,MMI_LD_TIMEOUT,45000);
    run(STALE_ACK,MMI_LD_TIMEOUT,45000);
    run(OTHER_TIMEOUT,MMI_LD_TIMEOUT,5000);
    run(MISMATCH,CP_LD_MALFORMED,0);
    run(FAILED,CP_LD_REMOTE,12000);
    run(AT_DEADLINE,MMI_LD_TIMEOUT,45000);
    run(RESET,MMI_LD_IO,0);
    return 0;
}
