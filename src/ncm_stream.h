/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_NCM_STREAM_H
#define MMI_NCM_STREAM_H
#include <stddef.h>
#include <stdint.h>
typedef int (*mmi_ncm_frame_fn)(void *,const unsigned char *,size_t);
struct mmi_ncm_stream {
 unsigned char buffer[65535];size_t used,expected,packet,rx_packet;uint16_t sequence;
 const char *reject_reason;
 unsigned rx_blocks,orphans,consecutive;int padding_allowed,failed;mmi_ncm_frame_fn frame;void *context;
};
int mmi_ncm_stream_init(struct mmi_ncm_stream *,size_t,mmi_ncm_frame_fn,void *);
int mmi_ncm_stream_init_duplex(struct mmi_ncm_stream *,size_t,size_t,mmi_ncm_frame_fn,void *);
int mmi_ncm_stream_feed(struct mmi_ncm_stream *,const unsigned char *,size_t);
int mmi_ncm_stream_finish(const struct mmi_ncm_stream *);
size_t mmi_ncm_stream_encode(struct mmi_ncm_stream *,unsigned char *,size_t,const unsigned char *,size_t);
#endif
