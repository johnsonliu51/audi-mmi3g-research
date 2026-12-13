/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_RX_TRACE_H
#define MMI_RX_TRACE_H
#include "ncm_stream.h"
#include <stdio.h>
#include <string.h>
/* Only resync at a new USB completion. Never search payload for forged NTHs
 * and never retry a directory, callback or USB error. No phone payload logs. */
static int trace_feed(struct mmi_ncm_stream *s,unsigned char *unused,
                      const unsigned char *data,size_t count)
{
 size_t used=s->used;
 (void)unused;
 if(s->failed)return -1;
 if(!mmi_ncm_stream_feed(s,data,count))return 0;
 printf("ncm_reject reason=%s prefix_bytes=%lu completion_bytes=%lu valid_blocks=%u\n",
        s->reject_reason?s->reject_reason:"stream_state",(unsigned long)used,(unsigned long)count,s->rx_blocks);
 if(!s->reject_reason || strcmp(s->reject_reason,"nth_signature") ||
    s->consecutive>=4 || s->orphans>=16)return -1;
 s->orphans++;s->consecutive++;s->failed=s->padding_allowed=0;s->reject_reason=NULL;
 printf("ncm_resync=discard_completion consecutive=%u total=%u\n",s->consecutive,s->orphans);
 return 0;
}
#endif
