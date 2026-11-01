/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_GF_STREAM_H
#define MMI_GF_STREAM_H
#include "video_session.h"
/* One short 800x480 stream -> 320x192 owned surface. Opens on first picture,
 * limits visible lifetime to 5 seconds, independent restore attempt at 8 sec.
 * New adapter is NOT field-tested; freshly discovered manager PID required. */
int mmi_gf_stream_output(long manager_pid,struct mmi_video_output *);
int mmi_gf_stream_cleanup_result(void);
int mmi_gf_stream_expired(void);
#endif
