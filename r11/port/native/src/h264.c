/* SPDX-License-Identifier: GPL-3.0-only. H264BSD baseline decoder adapter. */
#include "../include/cp_h264.h"
#include "../vendor/h264bsd/h264bsd_decoder.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
struct cp_h264 { storage_t storage;cp_h264_output output;void *context;unsigned failed,flushed,frames;unsigned char *input; };
static int in_use;
static int pictures(struct cp_h264 *d)
{
    unsigned char *picture;u32 id,idr,errors,crop,left,top,width,height;struct cp_h264_picture p;
    while ((picture=h264bsdNextOutputPicture(&d->storage,&id,&idr,&errors))!=NULL) {
        memset(&p,0,sizeof(p));p.i420=picture;p.width=h264bsdPicWidth(&d->storage)*16;p.height=h264bsdPicHeight(&d->storage)*16;
        if (!p.width || !p.height || p.width>800 || p.height>480) return -1;
        h264bsdCroppingParams(&d->storage,&crop,&left,&width,&top,&height);p.error_macroblocks=errors;
        p.left=crop?left:0;p.top=crop?top:0;p.visible_width=crop?width:p.width;p.visible_height=crop?height:p.height;
        if (!p.visible_width || !p.visible_height || p.left>p.width || p.top>p.height || p.visible_width>p.width-p.left || p.visible_height>p.height-p.top || errors) return -1;
        if (d->output(d->context,&p)) return -1;++d->frames;
    }return 0;
}
struct cp_h264 *cp_h264_create(cp_h264_output output,void *context)
{
    struct cp_h264 *d;if (!output || in_use) return NULL;d=calloc(1,sizeof(*d));if (!d) return NULL;d->output=output;d->context=context;d->input=malloc(524288);
    if (!d->input || h264bsdInit(&d->storage,1)!=H264BSD_RDY) { free(d->input);free(d);return NULL; }in_use=1;return d;
}
void cp_h264_destroy(struct cp_h264 *d)
{ if (d) { h264bsdShutdown(&d->storage);memset(d->input,0,524288);free(d->input);memset(d,0,sizeof(*d));free(d);in_use=0; } }
int cp_h264_feed(struct cp_h264 *d,const unsigned char *input,size_t length)
{
    size_t offset=0;u32 read,result;unsigned stalled=0;
    if (!d || !input || !length || length>524288 || d->failed || d->flushed) return -1;
    memcpy(d->input,input,length); /* The upstream decoder modifies input. */
    while (offset<length) {
        read=0;result=h264bsdDecode(&d->storage,d->input+offset,(u32)(length-offset),d->frames,&read);
        if (read>length-offset || result>H264BSD_HDRS_RDY) goto failed;
        if (result==H264BSD_HDRS_RDY) {
            unsigned width=h264bsdPicWidth(&d->storage),height=h264bsdPicHeight(&d->storage);
            if (!width || width>50 || !height || height>30 || h264bsdProfile(&d->storage)!=66) goto failed;
        }
        if (!read) { if (++stalled>3) goto failed; }else { offset+=read;stalled=0; }
        if (pictures(d)) goto failed;
    }return 0;
failed:d->failed=1;return -1;
}
int cp_h264_flush(struct cp_h264 *d)
{ if (!d || d->failed || d->flushed) return -1;d->flushed=1;h264bsdFlushBuffer(&d->storage);if (pictures(d)) { d->failed=1;return -1; }return 0; }
static int configure(void *context,const mmi_avc_config *config,const unsigned char *data,size_t n)
{
    struct cp_h264 *d=context;
    printf("video_backend=h264bsd profile=%u level=%u\n",config->profile,config->level);
    if (config->profile!=66 || d->failed) return -1;
    h264bsdShutdown(&d->storage);memset(&d->storage,0,sizeof(d->storage));d->flushed=0;
    if (h264bsdInit(&d->storage,1)!=H264BSD_RDY) { d->failed=1;return -1; }
    return cp_h264_feed(d,data,n);
}
static int frame(void *context,const unsigned char *data,size_t n,uint64_t sender)
{ (void)sender;return cp_h264_feed(context,data,n); }
int cp_h264_screen_decoder(struct cp_h264 *d,struct cp_screen_decoder *out)
{ if (!d || !out || d->failed) return -1;out->context=d;out->configure=configure;out->frame=frame;return 0; }
