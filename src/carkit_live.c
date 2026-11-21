/* SPDX-License-Identifier: GPL-3.0-only */
#include "carkit_live.h"
#include "protocol/iap2_link.h"
#include "protocol/iap2_csm.h"
#include <stdlib.h>
#include <string.h>
#define CAP 131072u
struct mmi_carkit_live {
 mmi_ld_stream stream;struct cp_wired *wired;struct iap2_link *link;
 mmi_csm_parser parser;unsigned char *storage,*output;size_t used;
 uint64_t now,blocked_since;int failed;
};
static int fail(struct mmi_carkit_live *s){if(s){s->failed=1;cp_wired_close(s->wired);}return -1;}
static int output(void *v,const unsigned char *p,size_t n){
 struct mmi_carkit_live *s=v;if(s->failed||!p||n>CAP-s->used)return -1;
 memcpy(s->output+s->used,p,n);s->used+=n;return 0;
}
static void message(void *v,uint16_t id,const unsigned char *p,size_t n){
 struct mmi_carkit_live *s=v;if(!s->failed&&cp_wired_message(s->wired,id,p,n,s->now))fail(s);
}
static int delivery(void *v,uint8_t session,const unsigned char *p,size_t n){
 struct mmi_carkit_live *s=v;
 if(session!=10||mmi_csm_feed(&s->parser,p,n,message,s)||s->failed)return -1;return 0;
}
static int clock_check(struct mmi_carkit_live *s){
 uint64_t t=s->stream.now_ms(s->stream.context);if(!t||t<s->now)return fail(s);s->now=t;return 0;
}
struct mmi_carkit_live *mmi_carkit_live_create(const mmi_ld_stream *stream,const struct cp_wired_config *config){
 struct mmi_carkit_live *s;
 if(!stream||!stream->read||!stream->write||!stream->now_ms||!config)return NULL;
 s=calloc(1,sizeof *s);if(!s)return NULL;s->stream=*stream;
 if(clock_check(s))goto bad;
 s->storage=malloc(MMI_CSM_MAX_FRAME);s->output=malloc(CAP);
 s->wired=cp_wired_create(config,s->now);s->link=iap2_link_create(s,output,delivery);
 if(!s->storage||!s->output||!s->wired||!s->link||mmi_csm_init(&s->parser,s->storage,MMI_CSM_MAX_FRAME)||iap2_link_start(s->link,1,s->now))goto bad;
 return s;
bad:mmi_carkit_live_destroy(s);return NULL;
}
int mmi_carkit_live_step(struct mmi_carkit_live *s){
 const unsigned char *tx;unsigned char rx[8192];size_t n;ptrdiff_t got;int r;
 if(!s||s->failed)return -1;
 if(clock_check(s)||cp_wired_tick(s->wired,s->now)||iap2_link_tick(s->link,s->now))return fail(s);
 if(iap2_link_state(s->link)==IAP2_NORMAL){
  r=cp_wired_take(s->wired,&tx,&n);if(r<0)return fail(s);
  if(r){r=iap2_link_send(s->link,10,tx,n,s->now);if(r<0||(!r&&cp_wired_consume(s->wired)))return fail(s);}
 }
 if(s->used){
  n=s->used;if(n>8192)n=8192;
  got=s->stream.write(s->stream.context,s->output,n,5);
  if(clock_check(s))return -1;
  if(got==-2){if(!s->blocked_since)s->blocked_since=s->now;else if(s->now-s->blocked_since>=1000)return fail(s);}
  else {if(got<=0||(size_t)got>n)return fail(s);s->blocked_since=0;s->used-=(size_t)got;memmove(s->output,s->output+got,s->used);}
 }
 got=s->stream.read(s->stream.context,rx,sizeof rx,5);
 if(clock_check(s))return -1;
 if(got==-2)return 0;
 if(got<=0||got>(ptrdiff_t)sizeof rx||iap2_link_feed(s->link,rx,(size_t)got,s->now)||s->failed)return fail(s);
 return 0;
}
struct cp_wired *mmi_carkit_live_wired(struct mmi_carkit_live *s){return s&&!s->failed?s->wired:NULL;}
void mmi_carkit_live_destroy(struct mmi_carkit_live *s){
 if(!s)return;if(s->link)iap2_link_eof(s->link);iap2_link_destroy(s->link);cp_wired_destroy(s->wired);
 if(s->storage){memset(s->storage,0,MMI_CSM_MAX_FRAME);free(s->storage);}
 if(s->output){memset(s->output,0,CAP);free(s->output);}memset(s,0,sizeof *s);free(s);
}
