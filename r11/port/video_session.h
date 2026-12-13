/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_VIDEO_SESSION_H
#define MMI_VIDEO_SESSION_H
#include "cp_airplay.h"
#include "cp_h264.h"
struct mmi_video_session;
struct mmi_video_output {
 void *context;
 int (*open)(void *,unsigned,unsigned);
 int (*picture)(void *,const struct cp_h264_picture *);
 /* Must tolerate partially failed open; called at most once. */
 void (*close)(void *);
};
/* Takes ownership of control only on successful create. Exactly one video
 * start per control lifetime. Never recreate a session with an owned control.
 * Single-thread API. Callbacks may request abort, NEVER destroy or feed,
 * on this object. Abort during decoder output is deferred until unwind. */
struct mmi_video_session *mmi_video_create(struct cp_airplay *,const struct mmi_video_output *);
int mmi_video_start(struct mmi_video_session *,uint64_t stream_id);
int mmi_video_record(struct mmi_video_session *);
int mmi_video_feed(struct mmi_video_session *,const unsigned char *,size_t);
int mmi_video_tick(struct mmi_video_session *);
int mmi_video_eof(struct mmi_video_session *);
void mmi_video_abort(struct mmi_video_session *);
void mmi_video_destroy(struct mmi_video_session *);
uint64_t mmi_video_frames(const struct mmi_video_session *);
#endif
