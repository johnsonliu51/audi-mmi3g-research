/* SPDX-License-Identifier: GPL-3.0-only. Authenticated AirPlay H.264 stream. */
#include "../include/cp_screen.h"
#include "../vendor/monocypher/monocypher.h"
#include <stdlib.h>
#include <string.h>
struct cp_screen {
    struct cp_screen_decoder decoder;mmi_avc_config config;
    unsigned char key[32],header[128],*body,*plain,*annexb;
    size_t header_used,body_used,body_size,maximum;
    uint64_t counter,frames;int failed,configured,waiting_idr,ended;
};
static uint32_t le32(const unsigned char *s) { return (uint32_t)s[0]|((uint32_t)s[1]<<8)|((uint32_t)s[2]<<16)|((uint32_t)s[3]<<24); }
static uint32_t be32(const unsigned char *s) { return (uint32_t)s[3]|((uint32_t)s[2]<<8)|((uint32_t)s[1]<<16)|((uint32_t)s[0]<<24); }
struct cp_screen *cp_screen_create(const unsigned char key[32],size_t maximum,const struct cp_screen_decoder *decoder)
{
    struct cp_screen *s;
    if (!key || !decoder || !decoder->configure || !decoder->frame || maximum<1024 || maximum>524288) return NULL;
    s=calloc(1,sizeof(*s));if (!s) return NULL;s->decoder=*decoder;s->maximum=maximum;memcpy(s->key,key,32);
    s->body=malloc(maximum+16);s->plain=malloc(maximum);s->annexb=malloc(maximum);
    if (!s->body || !s->plain || !s->annexb) { cp_screen_destroy(s);return NULL; }return s;
}
void cp_screen_destroy(struct cp_screen *s)
{
    if (!s) return;
    if (s->body) { crypto_wipe(s->body,s->maximum+16);free(s->body); }
    if (s->plain) { crypto_wipe(s->plain,s->maximum);free(s->plain); }
    if (s->annexb) { crypto_wipe(s->annexb,s->maximum);free(s->annexb); }
    crypto_wipe(s,sizeof(*s));free(s);
}
static int configure(struct cp_screen *s)
{
    const unsigned char *data=s->body;size_t length=s->body_size,i,bytes;uint32_t box;
    mmi_avc_config config;
    if (length>16384) return -1;
    if (!length || data[0]!=1) {
        int found=0;
        for (i=4;i+4<=length;++i) {
            if (!memcmp(data+i,"hvcC",4)) return -1; /* H.265 not advertised/supported. */
            if (memcmp(data+i,"avcC",4)) continue;
            box=be32(data+i-4);if (box<8 || box>length-(i-4) || found) return -1;
            data=s->body+i+4;length=box-8;found=1;break;
        }
        if (!found) return -1;
    }
    if (mmi_avc_config_parse(data,length,&config,s->annexb,s->maximum,&bytes) || config.prefix_bytes!=4) return -1;
    if (s->decoder.configure(s->decoder.context,&config,s->annexb,bytes)) return -1;
    s->config=config;s->configured=1;s->waiting_idr=1;return 0;
}
static int message(struct cp_screen *s)
{
    unsigned char nonce[12]={0};crypto_aead_ctx cipher;uint64_t counter=s->counter,time,seconds,fraction;
    size_t i,length,bytes,offset;unsigned idr=0;
    if (s->header[4]==1) return configure(s);
    if (s->header[4]!=0) return 0; /* Bounded unknown opcode; does not consume a frame nonce. */
    if (!s->configured || s->body_size<=16 || s->counter==UINT64_MAX) return -1;
    length=s->body_size-16;
    for (i=4;i<12;++i) { nonce[i]=(unsigned char)counter;counter>>=8; }
    crypto_aead_init_ietf(&cipher,s->key,nonce);
    if (crypto_aead_read(&cipher,s->plain,s->body+length,s->header,sizeof(s->header),s->body,length)) { crypto_wipe(&cipher,sizeof(cipher));return -1; }
    crypto_wipe(&cipher,sizeof(cipher));++s->counter;
    if (mmi_avc_annexb(s->plain,length,4,s->annexb,s->maximum,&bytes)) return -1;
    offset=0;
    while (offset<length) {
        uint32_t n=be32(s->plain+offset);unsigned type=s->plain[offset+4]&31;
        if ((s->plain[offset+4]&128) || !type || type>=24) return -1;
        if (type==5) idr=1;offset+=4+n;
    }
    if (s->waiting_idr && !idr) return 0;
    s->waiting_idr=0;fraction=le32(s->header+8);seconds=le32(s->header+12);
    time=seconds*1000000000+(fraction*1000000000>>32);
    if (s->decoder.frame(s->decoder.context,s->annexb,bytes,time)) return -1;
    ++s->frames;return 0;
}
int cp_screen_feed(struct cp_screen *s,const unsigned char *data,size_t length)
{
    size_t n;
    if (!s || (!data && length) || s->failed || s->ended) return -1;
    while (length) {
        if (s->header_used<128) {
            n=128-s->header_used;if (n>length) n=length;memcpy(s->header+s->header_used,data,n);s->header_used+=n;data+=n;length-=n;
            if (s->header_used!=128) continue;
            s->body_size=le32(s->header);s->body_used=0;
            if (!s->body_size || s->body_size>s->maximum+16) goto failed;
        }
        n=s->body_size-s->body_used;if (n>length) n=length;
        if (n) memcpy(s->body+s->body_used,data,n);s->body_used+=n;data+=n;length-=n;
        if (s->body_used==s->body_size) { if (message(s)) goto failed;s->header_used=0; }
    }return 0;
failed:s->failed=1;return -1;
}
int cp_screen_eof(struct cp_screen *s)
{ if (!s || s->ended || s->failed) return -1;s->ended=1;if (s->header_used || s->body_used!=s->body_size) { s->failed=1;return -1; }return 0; }
uint64_t cp_screen_frames(const struct cp_screen *s) { return s?s->frames:0; }
