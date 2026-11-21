/* SPDX-License-Identifier: GPL-3.0-only. Bounded baseline software fallback. */
#ifndef CP_H264_H
#define CP_H264_H
#include "cp_screen.h"
struct cp_h264;
/* I420 storage is borrowed until callback returns; consume/copy synchronously.
 * width/height are coded dimensions, crop fields specify visible pixels. */
struct cp_h264_picture { const unsigned char *i420;unsigned width,height,left,top,visible_width,visible_height,error_macroblocks; };
typedef int (*cp_h264_output)(void *,const struct cp_h264_picture *);
/* One software decoder per process, allocation budget 6 MiB. Baseline only,
 * max coded 800x480. No graphics/audio ownership or hardware decoder APIs. */
struct cp_h264 *cp_h264_create(cp_h264_output,void *);
int cp_h264_feed(struct cp_h264 *,const unsigned char *annexb,size_t);
int cp_h264_flush(struct cp_h264 *);
void cp_h264_destroy(struct cp_h264 *);
int cp_h264_screen_decoder(struct cp_h264 *,struct cp_screen_decoder *);
size_t cp_h264_memory_current(void);
size_t cp_h264_memory_peak(void);
#endif
