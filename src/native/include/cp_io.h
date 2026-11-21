/* SPDX-License-Identifier: GPL-3.0-only. Portable conversion, no device ownership. */
#ifndef CP_IO_H
#define CP_IO_H
#include <stddef.h>
#include <stdint.h>
enum cp_knob_button { CP_K_SELECT=1,CP_K_HOME=2,CP_K_BACK=4 };
struct cp_knob { uint32_t generation;unsigned buttons,active; };
int cp_knob_begin(struct cp_knob *,uint32_t generation);
/* Reject stale events. One report is buttons,x,y,wheel, relative signed 8-bit.
 * Caller must split larger wheel movements; never silently lose movement. */
int cp_knob_report(struct cp_knob *,uint32_t generation,unsigned buttons,int wheel,unsigned char report[4]);
int cp_knob_end(struct cp_knob *,unsigned char release_report[4]);
/* PCM signed16 only: byte-order conversion at a fixed clock, 1/2 channels,
 * stereo->mono rounded toward zero, mono->stereo duplication. No resampler,
 * AAC/ALAC decoder, audio clock or actual QNX sound resource is implied.
 * Entire call validated before output; in/out must not overlap. */
int cp_pcm16_convert(const unsigned char *,size_t,unsigned in_channels,int in_big_endian,
    unsigned char *,size_t,unsigned out_channels,int out_big_endian,size_t *written);
#endif
