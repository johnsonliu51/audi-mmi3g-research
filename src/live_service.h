/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_LIVE_SERVICE_H
#define MMI_LIVE_SERVICE_H
#include "receiver_session.h"
#include "lwip/netif.h"
#include "lwip/ip6_addr.h"
struct mmi_live_service;
struct mmi_live_service *mmi_live_service_create(struct netif *,const ip6_addr_t *,
 struct cp_wired *,const struct cp_airplay_config *,const struct mmi_video_output *,uint64_t now_ms);
unsigned mmi_live_service_port(const struct mmi_live_service *);
int mmi_live_service_step(struct mmi_live_service *,uint64_t now_ms);
uint64_t mmi_live_service_frames(const struct mmi_live_service *);
void mmi_live_service_destroy(struct mmi_live_service *);
#endif
