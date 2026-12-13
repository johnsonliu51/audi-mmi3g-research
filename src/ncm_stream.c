/* SPDX-License-Identifier: GPL-3.0-only. Bounded NTB16/Ethernet adapter. */
#include "ncm_stream.h"
#include "ncm_ntb16.h"
#include <string.h>
static unsigned le16(const unsigned char *p){return (unsigned)p[0]|((unsigned)p[1]<<8);}
struct datagrams {const unsigned char *base,*p[64];size_t n[64];unsigned count;int bad;};
static void collect(void *v,const uint8_t *p,size_t n){
 struct datagrams *d=v;if(d->count==64||n<14||n>1600){d->bad=1;return;}
 d->p[d->count]=p;d->n[d->count++]=n;
}
static int reject(struct mmi_ncm_stream *s,const char *reason){
 s->reject_reason=reason;
 return -1;
}
static int deliver(struct mmi_ncm_stream *s){
 struct datagrams d;unsigned table,table_count=0;unsigned i,j;
 memset(&d,0,sizeof d);d.base=s->buffer;
 if(mmi_ntb16_decode(s->buffer,s->expected,collect,&d)<0)return reject(s,"ntb16_directory");
 if(d.bad)return reject(s,"datagram_count_or_size");
 /* Reject data overlapping NTB headers, NDP tables or another datagram. The
  * underlying decoder already checked all table pointers and pointer cycles. */
 for(i=0;i<d.count;i++){
  size_t start=(size_t)(d.p[i]-d.base),end=start+d.n[i];if(start<12)return reject(s,"header_overlap");
  for(j=0;j<i;j++){size_t a=(size_t)(d.p[j]-d.base);if(start<a+d.n[j]&&a<end)return reject(s,"datagram_overlap");}
 }
 table=le16(s->buffer+10);
 while(table){
  unsigned length=le16(s->buffer+table+4);if(++table_count>64)return reject(s,"directory_count");
  for(i=0;i<d.count;i++){size_t a=(size_t)(d.p[i]-d.base);if(a<table+length&&table<a+d.n[i])return reject(s,"directory_overlap");}
  table=le16(s->buffer+table+6);
 }
 for(i=0;i<d.count;i++)if(s->frame(s->context,d.p[i],d.n[i]))return reject(s,"ethernet_input");
 return 0;
}
int mmi_ncm_stream_init(struct mmi_ncm_stream *s,size_t packet,mmi_ncm_frame_fn fn,void *ctx){
 return mmi_ncm_stream_init_duplex(s,packet,packet,fn,ctx);
}
int mmi_ncm_stream_init_duplex(struct mmi_ncm_stream *s,size_t in_packet,size_t out_packet,mmi_ncm_frame_fn fn,void *ctx){
 if(!s||!fn||(in_packet!=64&&in_packet!=512)||(out_packet!=64&&out_packet!=512))return -1;
 memset(s,0,sizeof *s);s->packet=out_packet;s->rx_packet=in_packet;s->frame=fn;s->context=ctx;return 0;
}
int mmi_ncm_stream_feed(struct mmi_ncm_stream *s,const unsigned char *p,size_t n){
 if(!s||s->failed||(!p&&n))return -1;
 while(n){
  size_t need,take;
  if(!s->used){if(s->padding_allowed&&!*p){p++;n--;s->padding_allowed=0;continue;}s->padding_allowed=0;}
  need=s->used<12?12:s->expected;take=need-s->used;if(take>n)take=n;
  memcpy(s->buffer+s->used,p,take);s->used+=take;p+=take;n-=take;
  if(s->used>=4&&memcmp(s->buffer,"NCMH",4)){reject(s,"nth_signature");goto failed;}
  if(s->used<12)continue;
  if(!s->expected){
   if(le16(s->buffer+4)!=12){reject(s,"nth_length");goto failed;}s->expected=le16(s->buffer+8);
   if(s->expected<12||s->expected>sizeof s->buffer){reject(s,"block_length");goto failed;}
  }
  if(s->used<s->expected)continue;
  if(deliver(s))goto failed;
  s->rx_blocks++;s->consecutive=0;
  s->padding_allowed=s->expected%s->rx_packet==0;s->used=0;s->expected=0;
 }
 return 0;
failed:s->failed=1;s->used=s->expected=0;return -1;
}
int mmi_ncm_stream_finish(const struct mmi_ncm_stream *s){return !s||s->failed||s->used?-1:0;}
size_t mmi_ncm_stream_encode(struct mmi_ncm_stream *s,unsigned char *out,size_t cap,const unsigned char *p,size_t n){
 size_t result;if(!s||s->failed||!p||n<14||n>1600)return 0;
 result=mmi_ntb16_encode(out,cap,p,n,s->sequence,s->packet);if(result)s->sequence++;return result;
}
