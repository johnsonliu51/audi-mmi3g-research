/* SPDX-License-Identifier: GPL-3.0-only */
#include "../include/cp_carkit_control.h"
#include "protocol/iap2_link.h"
#include "protocol/iap2_csm.h"
#include <stdlib.h>
#include <string.h>
#define OUTPUT_CAP 131072u
struct control {
    const mmi_ld_stream *stream;struct cp_wired *wired;struct iap2_link *link;
    mmi_csm_parser csm;unsigned char *storage,*output;size_t used;uint64_t now;
    int failed;
};
static int output(void *context,const unsigned char *p,size_t n)
{ struct control *c=context;if (n>OUTPUT_CAP-c->used) return -1;memcpy(c->output+c->used,p,n);c->used+=n;return 0; }
static void message(void *context,uint16_t id,const unsigned char *p,size_t n)
{ struct control *c=context;if (!c->failed && cp_wired_message(c->wired,id,p,n,c->now)) c->failed=1; }
static int delivery(void *context,uint8_t session,const unsigned char *p,size_t n)
{ struct control *c=context;if (session!=10 || mmi_csm_feed(&c->csm,p,n,message,c) || c->failed) return -1;return 0; }
static int flush(struct control *c,uint64_t deadline)
{
    size_t pos=0;uint64_t start=c->stream->now_ms(c->stream->context),now;ptrdiff_t n;uint32_t remaining;
    while (pos<c->used) {
        now=c->stream->now_ms(c->stream->context);if (now<start || now>=deadline || now-start>=1000) return -1;
        remaining=(uint32_t)(deadline-now);if (remaining>1000-(uint32_t)(now-start)) remaining=1000-(uint32_t)(now-start);
        n=c->stream->write(c->stream->context,c->output+pos,c->used-pos,remaining);if (n<=0 || (size_t)n>c->used-pos) return -1;pos+=(size_t)n;
    }c->used=0;return 0;
}
int cp_carkit_control(const mmi_ld_stream *stream,const struct cp_wired_config *config,unsigned timeout,int (*cancel)(void *),void *ctx,enum cp_wired_state *last)
{
    struct control *c;uint64_t start,now,deadline;unsigned char bytes[8192];const unsigned char *tx;size_t n;ptrdiff_t got;int rc=-1,result;uint32_t wait;
    if (!stream || !stream->read || !stream->write || !stream->now_ms || !config || !last || !timeout || timeout>30000) return -1;
    *last=CP_W_FAILED;start=stream->now_ms(stream->context);if (!start || start>UINT64_MAX-timeout) return -1;deadline=start+timeout;
    c=calloc(1,sizeof(*c));if (!c) return -1;c->stream=stream;c->now=start;c->storage=malloc(MMI_CSM_MAX_FRAME);c->output=malloc(OUTPUT_CAP);
    c->wired=cp_wired_create(config,start);c->link=iap2_link_create(c,output,delivery);
    if (!c->storage || !c->output || !c->wired || !c->link || mmi_csm_init(&c->csm,c->storage,MMI_CSM_MAX_FRAME) || iap2_link_start(c->link,1,start)) goto done;
    for (;;) {
        now=stream->now_ms(stream->context);if (now<c->now || now>=deadline || (cancel && cancel(ctx))) break;c->now=now;
        if (cp_wired_tick(c->wired,now) || iap2_link_tick(c->link,now) || flush(c,deadline)) break;
        if (iap2_link_state(c->link)==IAP2_NORMAL) {
            result=cp_wired_take(c->wired,&tx,&n);if (result<0) break;
            if (result) { result=iap2_link_send(c->link,10,tx,n,now);if (result<0 || (!result && cp_wired_consume(c->wired)) || flush(c,deadline)) break; }
        }
        if (cp_wired_state(c->wired)==CP_W_AVAILABLE) { rc=0;break; }
        now=stream->now_ms(stream->context);if (now<c->now || now>=deadline) break;c->now=now;wait=(uint32_t)(deadline-now);if (wait>100) wait=100;
        got=stream->read(stream->context,bytes,sizeof(bytes),wait);now=stream->now_ms(stream->context);if (now<c->now || now>=deadline) break;c->now=now;
        if (got==-2) continue;if (got<=0 || got>(ptrdiff_t)sizeof(bytes)) break;
        if (iap2_link_feed(c->link,bytes,(size_t)got,now) || c->failed) break;
    }
done:
    *last=cp_wired_state(c->wired);if (c->link) iap2_link_eof(c->link);iap2_link_destroy(c->link);cp_wired_destroy(c->wired);
    if (c->storage) { memset(c->storage,0,MMI_CSM_MAX_FRAME);free(c->storage); }if (c->output) { memset(c->output,0,OUTPUT_CAP);free(c->output); }memset(c,0,sizeof(*c));free(c);return rc;
}
