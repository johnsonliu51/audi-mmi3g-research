/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_VIDEO_TCP_H
#define MMI_VIDEO_TCP_H
#include "video_session.h"
struct mmi_video_tcp;
/* Borrows session. Caller destroys endpoint BEFORE session. Single thread;
 * output callbacks may abort the session, but never reenter/destroy endpoint.
 * Addresses must be explicit unicast IPv4. No wildcard bind or discovery.
 * Windows test caller initializes Winsock. QNX requires no such initialization. */
struct mmi_video_tcp *mmi_video_tcp_create(struct mmi_video_session *,const char *local,const char *peer);
/* Use only from authenticated SETUP. Returns the ACTUAL listening data port,
 * or zero on failure. One stream per lifetime; does not implement RTSP itself. */
unsigned mmi_video_tcp_setup(struct mmi_video_tcp *,uint64_t stream_id,uint64_t now_ms);
int mmi_video_tcp_record(struct mmi_video_tcp *);
/* One nonblocking accept/read per call, bounded to 16 KiB. 0=waiting/progress,
 * 1=clean video EOF, -1=error/timeout. No implicit worker thread. */
int mmi_video_tcp_step(struct mmi_video_tcp *,uint64_t now_ms);
void mmi_video_tcp_close(struct mmi_video_tcp *);
void mmi_video_tcp_destroy(struct mmi_video_tcp *);
#endif
