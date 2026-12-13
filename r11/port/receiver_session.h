/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_RECEIVER_SESSION_H
#define MMI_RECEIVER_SESSION_H
#include "video_session.h"
#include "cp_wired.h"
struct mmi_receiver_session;
struct mmi_music;
void mmi_receiver_music(struct mmi_receiver_session *,struct mmi_music *);
/* Borrows wired; all other protocol/media objects are owned. The AA05 gate is
 * the actual wired state machine, not a caller-supplied authorized boolean.
 * c.send/info/close retain c.context; c.setup/record/authorized are overridden.
 * One main-screen stream per lifetime. Single-thread, no callback reentry. */
struct mmi_receiver_session *mmi_receiver_create(const struct cp_airplay_config *,
 struct cp_wired *,const struct mmi_video_output *,const char *local,const char *peer,uint64_t now);
int mmi_receiver_control(struct mmi_receiver_session *,const unsigned char *,size_t,uint64_t now);
int mmi_receiver_step(struct mmi_receiver_session *,uint64_t now);
int mmi_receiver_eof(struct mmi_receiver_session *);
uint64_t mmi_receiver_frames(const struct mmi_receiver_session *);
void mmi_receiver_destroy(struct mmi_receiver_session *);
#endif
