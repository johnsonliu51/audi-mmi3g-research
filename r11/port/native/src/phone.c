/* SPDX-License-Identifier: GPL-3.0-only */
#define _POSIX_C_SOURCE 200112L
#include "../include/cp_phone.h"
#include "protocol/usbmux_host.h"
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
struct cp_phone { mmi_mux_host host;struct cp_usb *usb;unsigned streams;uint32_t sequence;uint64_t last; };
struct connection { struct cp_phone *phone;mmi_mux_connection_handle handle; };
static uint64_t now(void)
{ struct timespec t;if (clock_gettime(CLOCK_MONOTONIC,&t)) return 0;return (uint64_t)t.tv_sec*1000+(unsigned)t.tv_nsec/1000000; }
static uint32_t left(struct cp_phone *p,uint64_t start,uint32_t timeout)
{ uint64_t t=now();if (!t || t<p->last || t<start || t-start>=timeout) return 0;p->last=t;return timeout-(uint32_t)(t-start); }
static int send_usb(void *p,const uint8_t *data,size_t length,uint32_t timeout)
{
    struct cp_phone *phone=p;
    int rc=cp_usb_write(phone->usb,data,length,timeout);
    if (rc) fprintf(stderr,"usbmux_bulk_write_failed bytes=%lu result=%d\n",(unsigned long)length,rc);
    return rc;
}
static void mux_diagnostic(void *context,const char *event,uint32_t a,uint32_t b)
{
    (void)context;
    if (!strcmp(event,"mux.conn.ack_timeout"))
        fprintf(stderr,"mux_ack_timeout=1 port=%lu outstanding_bytes=%lu\n",(unsigned long)a,(unsigned long)b);
    if (!strcmp(event,"mux.conn.reply_ack"))
        printf("pair_ack_remaining_ms=%lu\n",(unsigned long)b);
    if (!strcmp(event,"mux.host.error") || !strcmp(event,"mux.host.state") || !strcmp(event,"mux.conn.error"))
        fprintf(stderr,"%s a=%lu b=%lu\n",event,(unsigned long)a,(unsigned long)b);
}
static void close_usb(void *p)
{ struct cp_phone *phone=p;cp_usb_close(phone->usb);phone->usb=NULL; }
static int pump(struct cp_phone *p,uint64_t start,uint32_t timeout)
{
    unsigned char b[8192];size_t n=0;int rc;uint32_t remaining=left(p,start,timeout);
    if (!remaining) return -2;if (remaining>250) remaining=250;
    rc=cp_usb_read(p->usb,b,sizeof(b),&n,remaining);
    p->last=now();if (!p->last || p->last<start) return -1;
    if (rc<0) { fprintf(stderr,"usbmux_bulk_read_failed result=%d\n",rc);mmi_mux_host_transport_failed(&p->host,p->last);return -1; }
    if (n && mmi_mux_host_feed(&p->host,b,n,p->last)<0) return -1;
    if (mmi_mux_host_tick(&p->host,p->last)<0) return -1;return 0;
}
static int pair_sent(void *context,uint32_t remaining)
{
    struct connection *c=context;
    uint32_t window=remaining>60000u?60000u:remaining;
    int rc=mmi_mux_host_wait_reply_ack(&c->phone->host,c->handle,now(),window);
    if (rc) return rc==MMI_MUX_HOST_TIMEOUT?MMI_LD_TIMEOUT:MMI_LD_IO;
    printf("pair_reply_window_ms=%lu ack_required=1\n",(unsigned long)window);
    return 0;
}
static ptrdiff_t receive_stream(void *context,uint8_t *data,size_t length,uint32_t timeout)
{
    struct connection *c=context;struct cp_phone *p=c->phone;uint64_t start=now();size_t n;int rc;
    if (!data || !length || !timeout || timeout>300000 || !start) return -1;
    for (;;) {
        n=0;rc=mmi_mux_host_receive(&p->host,c->handle,data,length,&n,now());
        if (n) return (ptrdiff_t)n;
        if (rc==MMI_MUX_HOST_EOF) return 0;if (rc<0) { fprintf(stderr,"mux_stream_receive_error=%d\n",rc);return rc==MMI_MUX_HOST_TIMEOUT?-2:-1; }
        rc=pump(p,start,timeout);if (rc) return rc;
    }
}
static ptrdiff_t send_stream(void *context,const uint8_t *data,size_t length,uint32_t timeout)
{
    struct connection *c=context;struct cp_phone *p=c->phone;uint64_t start=now();size_t n;int rc;
    if (!data || !length || !timeout || timeout>300000 || !start) return -1;
    for (;;) {
        n=0;rc=mmi_mux_host_send(&p->host,c->handle,data,length,&n,now());
        if (rc<0) { fprintf(stderr,"mux_stream_send_error=%d\n",rc);return rc==MMI_MUX_HOST_TIMEOUT?-2:-1; }if (n) return (ptrdiff_t)n;
        rc=pump(p,start,timeout);if (rc) return rc;
    }
}
static uint64_t clock_stream(void *context) { (void)context;return now(); }
static void close_stream(void *context)
{
    struct connection *c=context;
    mmi_mux_host_connection_abort(&c->phone->host,c->handle,now());
    mmi_mux_host_connection_release(&c->phone->host,c->handle);
    --c->phone->streams;memset(c,0,sizeof(*c));free(c);
}
struct cp_phone *cp_phone_open(const struct cp_usb_info *info,char *error,size_t capacity)
{
    struct cp_phone *p=calloc(1,sizeof(*p));mmi_mux_host_transport t;uint64_t start;
    if (!p) { if (capacity && error) error[0]=0;return NULL; }
    p->usb=cp_usb_open(info,error,capacity);if (!p->usb) { free(p);return NULL; }
    puts("usbmux_pipes=acquired configuration_confirmed=1");
    memset(&t,0,sizeof(t));t.context=p;t.write_all=send_usb;t.close_transport=close_usb;t.diagnostic=mux_diagnostic;
    if (mmi_mux_host_init(&p->host,&t)) { close_usb(p);free(p);return NULL; }
    start=p->last=now();
    if (!start || mmi_mux_host_start(&p->host,start,5000)) goto failed;
    while (p->host.state==MMI_MUX_HOST_WAIT_VERSION) if (pump(p,start,5000)) goto failed;
    if (p->host.state!=MMI_MUX_HOST_READY) goto failed;
    p->sequence=(uint32_t)start;return p;
failed:
    fprintf(stderr,"usbmux_version_failed state=%d error=%d\n",(int)p->host.state,p->host.failure);
    if(error && capacity)snprintf(error,capacity,"USBMUX version handshake failed");
    mmi_mux_host_close(&p->host,now());mmi_mux_host_clear(&p->host);close_usb(p);free(p);return NULL;
}
int cp_phone_connect(struct cp_phone *p,uint16_t port,uint32_t timeout,mmi_ld_stream *out)
{
    struct connection *c;uint64_t start;int rc,failure;mmi_mux_connection_state state;
    if (!p || !out || !port || !timeout || timeout>300000 || p->host.state!=MMI_MUX_HOST_READY) return -1;
    c=calloc(1,sizeof(*c));if (!c) return -1;c->phone=p;start=now();
    if (!start || mmi_mux_host_connect(&p->host,port,p->sequence+=65537,start,timeout,&c->handle)) { free(c);return -1; }
    ++p->streams;
    for (;;) {
        rc=mmi_mux_host_connection_status(&p->host,c->handle,&state,&failure);
        if (rc || state==MMI_MUX_CONN_FAILED || state==MMI_MUX_CONN_CLOSED) break;
        if (state==MMI_MUX_CONN_OPEN) {
            memset(out,0,sizeof(*out));out->context=c;out->read=receive_stream;out->write=send_stream;out->now_ms=clock_stream;out->close=close_stream;
            if (port==MMI_MUX_HOST_LOCKDOWN_PORT) out->pair_sent=pair_sent;
            return 0;
        }
        if (pump(p,start,timeout)) break;
    }
    close_stream(c);return -1;
}
int cp_phone_close(struct cp_phone *p)
{ if (!p) return 0;if (p->streams) return -1;mmi_mux_host_close(&p->host,now());mmi_mux_host_clear(&p->host);close_usb(p);free(p);return 0; }
