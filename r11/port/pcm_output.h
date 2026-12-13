/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_PCM_OUTPUT_H
#define MMI_PCM_OUTPUT_H
#include <stddef.h>
struct pcm_output;
struct pcm_output *pcm_open_media(unsigned rate,unsigned *fragment);
int pcm_write_media(struct pcm_output *,const void *,size_t);
void pcm_close_media(struct pcm_output *);
#endif
