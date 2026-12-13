/* Serialized bulk I/O for QNX usbdi. The callback cookie belongs to the open
 * transport, so a delayed callback never points into a returned stack frame. */
#ifndef MMI_QNX_BULK_WAIT_H
#define MMI_QNX_BULK_WAIT_H
#include <errno.h>
#include <semaphore.h>
#include <stdio.h>
#include <time.h>

struct bulk_wait {
    sem_t done;
    int initialized, pending, reported;
};
typedef int (*bulk_submit_fn)(struct usbd_urb *,struct usbd_pipe *,
    void (*)(struct usbd_urb *,struct usbd_pipe *,void *),void *,_uint32);
typedef int (*bulk_status_fn)(struct usbd_urb *,_uint32 *,_uint32 *);

static void bulk_notification(struct usbd_urb *urb,struct usbd_pipe *pipe,void *cookie)
{
    struct bulk_wait *wait=cookie;
    (void)urb; (void)pipe;
    sem_post(&wait->done);
}

static int bulk_completion_result(int rc,_uint32 status,_uint32 actual,
                                  _uint32 requested,int input)
{
    if (actual>requested || (status & USBD_USB_STATUS_MASK)) return -1;
    /* K0742 reports CMP_ERR together with TIMEOUT on an expired URB. */
    if ((rc==0 || rc==ETIMEDOUT) &&
        (status==USBD_STATUS_TIMEOUT ||
         (rc==ETIMEDOUT && status==(USBD_STATUS_CMP_ERR | USBD_STATUS_TIMEOUT)))) {
        if (!actual) return 1;
        return -1;
    }
    if (rc || (status & USBD_URB_STATUS_MASK)!=USBD_STATUS_CMP) return -1;
    return input || actual==requested ? 0 : -1;
}

static int bulk_transfer(struct bulk_wait *wait,bulk_submit_fn submit,bulk_status_fn query,
                         struct usbd_urb *urb,struct usbd_pipe *pipe,_uint32 timeout,
                         _uint32 requested,int input,const char *name,_uint32 *actual)
{
    struct timespec until;
    _uint32 status=0;
    int rc, result;
    *actual=0;
    if (wait->pending) return -1;
    if (!wait->initialized) {
        if (sem_init(&wait->done,0,0)) {
            fprintf(stderr,"usb_bulk path=%s phase=sem_init errno=%d\n",name,errno);
            return -1;
        }
        wait->initialized=1;
    }
    if (clock_gettime(CLOCK_REALTIME,&until)) {
        fprintf(stderr,"usb_bulk path=%s phase=clock errno=%d\n",name,errno);
        return -1;
    }
    /* Driver timeout plus a bounded allowance for dispatching its callback. */
    until.tv_sec+=timeout/1000+1;
    until.tv_nsec+=(timeout%1000)*1000000L;
    if (until.tv_nsec>=1000000000L) { ++until.tv_sec; until.tv_nsec-=1000000000L; }
    wait->pending=1;
    rc=submit(urb,pipe,bulk_notification,wait,timeout);
    if (rc) {
        wait->pending=0;
        fprintf(stderr,"usb_bulk path=%s phase=submit rc=%d requested=%lu\n",
                name,rc,(unsigned long)requested);
        return -1;
    }
    do { rc=sem_timedwait(&wait->done,&until); } while (rc && errno==EINTR);
    if (rc) {
        fprintf(stderr,"usb_bulk path=%s phase=callback_wait errno=%d requested=%lu\n",
                name,errno,(unsigned long)requested);
        return -1;
    }
    wait->pending=0;
    rc=query(urb,&status,actual);
    result=bulk_completion_result(rc,status,*actual,requested,input);
    if (result<0 || !(wait->reported & (input?1:2)) || (result && !input)) {
        fprintf(stderr,"usb_bulk path=%s phase=completion rc=%d status=0x%08lx requested=%lu actual=%lu result=%d\n",
                name,rc,(unsigned long)status,(unsigned long)requested,(unsigned long)*actual,result);
        wait->reported|=input?1:2;
    }
    return result;
}
static void bulk_wait_release(struct bulk_wait *wait)
{
    if (wait->initialized && !wait->pending) sem_destroy(&wait->done);
}
#endif
