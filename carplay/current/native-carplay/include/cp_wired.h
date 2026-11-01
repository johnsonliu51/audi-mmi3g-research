/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_WIRED_H
#define CP_WIRED_H
#include "cp_auth.h"
enum cp_wired_state { CP_W_IDENTIFY,CP_W_AUTH,CP_W_AVAILABLE,CP_W_STARTED,CP_W_FAILED,CP_W_CLOSED };
struct cp_wired;
struct cp_wired_config {
    const char *name,*model,*manufacturer,*serial,*firmware,*hardware;
    unsigned usb_interface;
    struct cp_identity_provider identity;
};
/* One instance per owned CSM channel, serialized calls. No USB configuration changes.
 * Output is queued; take/consume OUTSIDE iAP2 feed callbacks to avoid reentry.
 * take returns borrowed bytes; consume only after link accepted the entire frame. */
struct cp_wired *cp_wired_create(const struct cp_wired_config *,uint64_t now_ms);
int cp_wired_message(struct cp_wired *,uint16_t,const unsigned char *,size_t,uint64_t);
int cp_wired_take(struct cp_wired *,const unsigned char **,size_t *);
int cp_wired_consume(struct cp_wired *);
/* Call only for an actually bound endpoint, accessible on the phone's owned network.
 * IPv6 is a numeric link-local address without a host-specific scope suffix. */
int cp_wired_endpoint(struct cp_wired *,const char *ipv6,unsigned port,const unsigned char public_key[32],const char *source_version);
int cp_wired_tick(struct cp_wired *,uint64_t);
enum cp_wired_state cp_wired_state(const struct cp_wired *);
void cp_wired_close(struct cp_wired *);
void cp_wired_destroy(struct cp_wired *);
#endif
