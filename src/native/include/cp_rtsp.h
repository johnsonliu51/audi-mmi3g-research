/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_RTSP_H
#define CP_RTSP_H
#include <stddef.h>
#include <stdint.h>
struct cp_rtsp;
struct cp_rtsp_request { char method[24],path[512],protocol[16],content_type[128];uint32_t cseq;int has_cseq;const unsigned char *body;size_t length; };
typedef int (*cp_rtsp_request_callback)(void *,const struct cp_rtsp_request *);
struct cp_rtsp *cp_rtsp_create(cp_rtsp_request_callback,void *);
int cp_rtsp_feed(struct cp_rtsp *,const unsigned char *,size_t);
int cp_rtsp_eof(struct cp_rtsp *);
void cp_rtsp_destroy(struct cp_rtsp *);
int cp_rtsp_response(const struct cp_rtsp_request *,unsigned status,const char *content_type,
    const unsigned char *body,size_t,unsigned char *out,size_t,size_t *written);
#endif
