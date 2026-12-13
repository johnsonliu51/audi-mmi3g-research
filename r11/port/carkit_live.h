/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_CARKIT_LIVE_H
#define MMI_CARKIT_LIVE_H
#include "cp_wired.h"
#include "protocol/lockdown_channel.h"
struct mmi_carkit_live;
/* Borrows stream (including its lifetime). Does not close or destroy it.
 * One serialized caller. Each step performs at most one short read/write.
 * Successful authentication retains iAP2 and cp_wired for endpoint announcement.
 * Never manufacture authentication: authorization is cp_wired's actual AA05. */
struct mmi_carkit_live *mmi_carkit_live_create(const mmi_ld_stream *,const struct cp_wired_config *);
/* Observe peer messages on an already paired CarKit stream, without an identity response. */
struct mmi_carkit_live *mmi_carkit_live_observer(const mmi_ld_stream *);
int mmi_carkit_live_step(struct mmi_carkit_live *);
struct cp_wired *mmi_carkit_live_wired(struct mmi_carkit_live *);
void mmi_carkit_live_destroy(struct mmi_carkit_live *);
#endif
