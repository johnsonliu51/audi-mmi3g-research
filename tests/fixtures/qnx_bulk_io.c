/* Exercise the receiver's actual mux I/O functions on Windows, with a fake
 * USB device and the host's real semaphore, clock and callback thread. */
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
typedef uint32_t _uint32;
#define URB_DIR_IN 1
#define URB_DIR_OUT 2
#define URB_SHORT_XFER_OK 4
#define BUFFER_SIZE 8192
#define USBD_URB_STATUS_MASK 0xff000000u
#define USBD_USB_STATUS_MASK 0x00ffffffu
#define USBD_STATUS_CMP 0x01000000u
#define USBD_STATUS_TIMEOUT 0x04000000u
struct usbd_pipe { int input; };
struct usbd_urb { _uint32 n; int input; };
#include "qnx_bulk_wait.h"
struct cp_usb {
    struct { bulk_submit_fn io; bulk_status_fn status;
             int (*bulk)(struct usbd_urb *,_uint32,void *,_uint32); } a;
    struct bulk_wait bulk_wait;
    struct usbd_urb *urb;
    struct usbd_pipe *in,*out;
    unsigned char *buffer;
    unsigned out_packet;
};
static int was_removed(void) { return 0; }
#include "usb-r6-io.inc"
static const char *scenario;
static int is(const char *s) { return !strcmp(scenario,s); }
struct mock_context {struct { bulk_submit_fn io; bulk_status_fn status; } a;};
struct bulk {
    struct mock_context *c;
    pthread_mutex_t lock;
    struct bulk_wait tx_wait;
    struct usbd_pipe *in,*out;
    struct usbd_urb *rx,*tx;
    unsigned char *rxbuf,*txbuf;
    int (*setup_bulk)(struct usbd_urb *,_uint32,void *,_uint32);
    int removed,closing,error,pending,completed,rx_reported;
    unsigned received,rx_status,tx_timeouts;
};
struct live_net {int stream;};
static int mmi_ncm_stream_feed(int *stream,unsigned char *data,unsigned n)
{
    assert(n==64 && data[0]==0x42); ++*stream;return is("ncm_frame_error");
}
#include "ncm-r6-io.inc"
static unsigned setups,submits,queries;
static _uint32 lengths[4];
static void (*notify)(struct usbd_urb *,struct usbd_pipe *,void *);
static void *cookie;
static struct usbd_urb urb;
static struct usbd_pipe rx={1},tx={0};
static pthread_t worker;
static void *delayed(void *unused)
{
    struct timespec pause={0,15000000L};
    (void)unused; nanosleep(&pause,NULL);notify(&urb,&tx,cookie);return NULL;
}
static int setup(struct usbd_urb *u,_uint32 flags,void *data,_uint32 n)
{
    assert(setups<4); lengths[setups++]=n; u->n=n; u->input=(flags&URB_DIR_IN)!=0;
    if(u->input) memset(data,0x42,n);
    return is("setup_error") ? EINVAL : 0;
}
static int submit(struct usbd_urb *u,struct usbd_pipe *pipe,
                  void (*cb)(struct usbd_urb *,struct usbd_pipe *,void *),void *ctx,_uint32 timeout)
{
    assert(cb && ctx && timeout && pipe->input==u->input);
    ++submits;
    if(is("submit_error")||is("ncm_rx_submit"))return ENODEV;
    cookie=ctx;notify=cb;
    if(is("delayed"))assert(!pthread_create(&worker,NULL,delayed,NULL));
    else if(!is("late"))cb(u,pipe,ctx);
    return 0;
}
static int status(struct usbd_urb *u,_uint32 *s,_uint32 *n)
{
    ++queries; *n=u->n; *s=USBD_STATUS_CMP;
    if(is("short_out") || is("short_in"))--*n;
    if(is("overrun"))++*n;
    if(is("stall")||is("ncm_rx_stall")){*s=0x02000004;return EIO;}
    if(is("driver_timeout")||is("ncm_rx_timeout")||is("ncm_out_timeout")){
        *s=USBD_STATUS_TIMEOUT;*n=0;return ETIMEDOUT;
    }
    if(is("ncm_rx")||is("ncm_frame_error"))*n=64;
    return 0;
}
int main(int argc,char **argv)
{
    unsigned char dma[BUFFER_SIZE],data[1024]={0};
    struct cp_usb u={{submit,status,setup},{0},&urb,&rx,&tx,dma,512};
    size_t n=0;
    int rc;
    assert(argc==2);scenario=argv[1];
    if(!strncmp(scenario,"ncm_",4)){
        unsigned char ncm_dma[32768];
        struct live_net net={0};
        struct mock_context ctx={{submit,status}};
        struct bulk b={0};
        pthread_mutex_init(&b.lock,NULL);
        b.c=&ctx;b.in=&rx;b.out=&tx;b.rx=b.tx=&urb;
        b.rxbuf=b.txbuf=ncm_dma;b.setup_bulk=setup;
        if(!strncmp(scenario,"ncm_out",7)){
            rc=bulk_write(&b,data,64);
            assert(is("ncm_out") ? (rc==0 && !b.tx_timeouts) : (rc<0 && b.tx_timeouts==1));
        } else {
            rc=poll_bulk(&b,&net);
            if(is("ncm_rx_submit"))assert(rc<0 && !queries);
            else {
                assert(!rc && b.completed);
                rc=poll_bulk(&b,&net);
                assert(is("ncm_rx_stall")||is("ncm_frame_error") ? rc<0 : rc==0);
                assert(net.stream==(is("ncm_rx")||is("ncm_frame_error")));
            }
        }
        bulk_wait_release(&b.tx_wait);pthread_mutex_destroy(&b.lock);
        return 0;
    }
    if(is("short_in")||is("driver_timeout")||is("overrun")){
        rc=cp_usb_read(&u,data,20,&n,100);
        if(is("short_in"))assert(rc==0 && n==19 && data[18]==0x42);
        if(is("driver_timeout"))assert(rc==1 && !n);
        if(is("overrun"))assert(rc<0 && !n && data[0]==0);
    }else{
        rc=cp_usb_write(&u,data,is("zlp")?512:20,is("late")?50:1000);
        if(is("success")||is("delayed")||is("zlp"))assert(!rc);
        else assert(rc<0);
        if(is("setup_error"))assert(submits==0 && queries==0);
        if(is("submit_error"))assert(submits==1 && queries==0 && !u.bulk_wait.pending);
        if(is("zlp"))assert(setups==2 && lengths[0]==512 && lengths[1]==0 && queries==2);
        if(is("success")||is("delayed"))assert(setups==1 && lengths[0]==20 && queries==1);
        if(is("late")){
            assert(u.bulk_wait.pending && !queries && submits==1);
            assert(cp_usb_write(&u,data,20,100)<0 && setups==1);
            notify(&urb,&tx,cookie); /* cookie still valid after returning */
            assert(!sem_trywait(&u.bulk_wait.done));u.bulk_wait.pending=0;
        }
        if(is("delayed"))pthread_join(worker,NULL);
    }
    bulk_wait_release(&u.bulk_wait);
    return 0;
}
