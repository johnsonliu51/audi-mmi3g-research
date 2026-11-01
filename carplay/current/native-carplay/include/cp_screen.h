/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_SCREEN_H
#define CP_SCREEN_H
#include "protocol/avc_nal.h"
struct cp_screen;
struct cp_screen_decoder {
    void *context;
    int (*configure)(void *,const mmi_avc_config *,const unsigned char *annexb,size_t);
    int (*frame)(void *,const unsigned char *annexb,size_t,uint64_t sender_nanoseconds);
};
/* One object per authenticated DataStream and key. Starting a new connection
 * requires a NEW object and a newly negotiated key. Never reset the nonce. */
struct cp_screen *cp_screen_create(const unsigned char key[32],size_t maximum_frame,const struct cp_screen_decoder *);
int cp_screen_feed(struct cp_screen *,const unsigned char *,size_t);
int cp_screen_eof(struct cp_screen *);
void cp_screen_destroy(struct cp_screen *);
uint64_t cp_screen_frames(const struct cp_screen *);
#endif
