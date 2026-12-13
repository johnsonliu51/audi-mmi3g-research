/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_GF_STREAM_H
#define MMI_GF_STREAM_H
#include "video_session.h"
/* Open on the first decoded picture. A session retains the display until
 * teardown. The explicit short trial retains its original five-second limit. */
int mmi_gf_stream_output(long manager_pid,struct mmi_video_output *,int continuous);
int mmi_gf_stream_cleanup_result(void);
int mmi_gf_stream_expired(void);
#endif
