/* SPDX-License-Identifier: GPL-3.0-only. H264BSD allocator adapter. */
#include "../vendor/h264bsd/H264SwDecApi.h"
#include "../include/cp_h264.h"
#include <stdlib.h>
#include <string.h>
union allocation { struct { size_t bytes; } value;double align;void *pointer; };
static size_t current,peak;
void *H264SwDecMalloc(u32 count,u32 size)
{
    union allocation *p;size_t bytes;
    if (!count || !size || count>6u*1024u*1024u/size) return NULL;bytes=(size_t)count*size;
    if (bytes>6u*1024u*1024u-current) return NULL;p=malloc(sizeof(*p)+bytes);if (!p) return NULL;p->value.bytes=bytes;current+=bytes;if (current>peak) peak=current;return p+1;
}
void H264SwDecFree(void *data) { union allocation *p;if (!data) return;p=(union allocation *)data-1;current-=p->value.bytes;free(p); }
void H264SwDecMemcpy(void *out,void *in,u32 n) { memcpy(out,in,n); }
void H264SwDecMemset(void *out,i32 value,u32 n) { memset(out,value,n); }
void H264SwDecTrace(char *text) { (void)text; }
size_t cp_h264_memory_current(void) { return current; }
size_t cp_h264_memory_peak(void) { return peak; }
