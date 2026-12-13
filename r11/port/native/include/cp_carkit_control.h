/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_CARKIT_CONTROL_H
#define CP_CARKIT_CONTROL_H
#include "cp_wired.h"
#include "protocol/lockdown_channel.h"
/* Borrows stream; caller always closes it. 0 requires actual AA05. No network
 * advertisement, USB mode switch or resource ownership. timeout<=30000ms. */
int cp_carkit_control(const mmi_ld_stream *,const struct cp_wired_config *,unsigned timeout_ms,
    int (*cancel)(void *),void *cancel_context,enum cp_wired_state *last_state);
#endif
