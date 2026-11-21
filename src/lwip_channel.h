/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_LWIP_CHANNEL_H
#define MMI_LWIP_CHANNEL_H
#include <stddef.h>
#include "lwip/netif.h"
#include "lwip/ip6_addr.h"
struct mmi_lwip_channel;
/* Single main thread. Protocol callbacks run in step(), never from lwIP.
 * Callback may enqueue output or abort, but cannot destroy/reenter step().
 * data: 0 consumed, 1 backpressure (no side effects), -1 failed.
 * Peer must be learned from the owned phone link, never a wildcard.
 * Caller must implement actual authorization before exposing CarPlay services. */
struct mmi_lwip_ops {void *context;int (*data)(void *,const unsigned char *,size_t);void (*eof)(void *);};
struct mmi_lwip_channel *mmi_lwip_listen(struct netif *,const ip6_addr_t *peer,unsigned port,const struct mmi_lwip_ops *);
unsigned mmi_lwip_port(const struct mmi_lwip_channel *);
/* Output is copied atomically: 0 accepted, 1 full, -1 closed/error. */
int mmi_lwip_send(struct mmi_lwip_channel *,const unsigned char *,size_t);
int mmi_lwip_step(struct mmi_lwip_channel *);
void mmi_lwip_abort(struct mmi_lwip_channel *);
void mmi_lwip_destroy(struct mmi_lwip_channel *);
#endif
