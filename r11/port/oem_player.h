/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef R9_PLAYER_H
#define R9_PLAYER_H
#include <stdint.h>
#include <stddef.h>
struct player;
struct player *player_start(const unsigned char *,size_t,const unsigned char *,size_t);
int player_push(struct player *,const unsigned char *,size_t);
int player_status(struct player *,unsigned *ms,unsigned *slots);
struct player *player_audio_start(unsigned,int);
int player_audio_write(struct player *,const void *,size_t);
void player_stop(struct player *);
uint64_t player_clock(void);
int mmi_vcap_open(void);
int mmi_vcap_enable(void);
int mmi_vcap_owned(void);
int mmi_vcap_close(void);
#endif
