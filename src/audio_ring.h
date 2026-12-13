/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef R10_AUDIO_RING_H
#define R10_AUDIO_RING_H
#include <stdint.h>
#include <stddef.h>
#define AUDIO_CAP 327680U
#define AUDIO_HEAD 44U
struct audio_ring {
 unsigned rate,length;
 volatile unsigned produced,consumed;
 unsigned char header[AUDIO_HEAD],bytes[AUDIO_CAP];
};
int audio_init(struct audio_ring *,unsigned rate,int tone);
int audio_append(struct audio_ring *,const void *,size_t);
int audio_read(struct audio_ring *,unsigned,void *,unsigned);
#endif
