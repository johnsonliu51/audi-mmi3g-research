/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_PHONE_LINK_H
#define MMI_PHONE_LINK_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <signal.h>
struct mmi_ncm_interface {
 unsigned configuration,control,data,alternate,in_endpoint,out_endpoint;
 unsigned in_packet,out_packet,mac_string,usbmux_interface,data_protocol,apple_ethernet;
 unsigned notification_in,control_string,data_string,carplay_label,ncm_caps;
};
struct mmi_mux_interface {
 unsigned configuration,number,in_endpoint,out_endpoint,in_packet,out_packet,interfaces;
};
#define MMI_MAX_NCM_FUNCTIONS 16
struct mmi_phone_config {
 struct mmi_mux_interface mux;
 struct mmi_ncm_interface networks[MMI_MAX_NCM_FUNCTIONS];
 unsigned count;
};
/* Parse each CDC Union under its own control interface. Return 0 for a
 * structurally valid configuration, including one with no USB network. */
int mmi_decode_phone_config(const unsigned char *,size_t,struct mmi_phone_config *);
/* Complete raw USB configuration, including its functional descriptors. */
int mmi_ncm_configuration(const unsigned char *,size_t,struct mmi_ncm_interface *);
int mmi_phone_configuration(const unsigned char *,size_t,struct mmi_ncm_interface *,struct mmi_mux_interface *);
int mmi_prefer_mux(const struct mmi_mux_interface *,const struct mmi_mux_interface *,unsigned active);
void mmi_consider_ncm(const struct mmi_ncm_interface *,struct mmi_ncm_interface *best,unsigned *matches);
struct mmi_phone_snapshot {
 unsigned phones,bus,address,generation,bcd,configuration;
 unsigned char serial[252];size_t serial_length;
 int network_present;struct mmi_ncm_interface network;
 struct mmi_mux_interface mux;
 unsigned layout_unresolved;
};
struct mmi_mode_reply { int submitted,completed;unsigned actual,value; };
struct mmi_phone_ops {
 void *context;
 int (*snapshot)(void *,struct mmi_phone_snapshot *);
 int (*reservation_and_no_owners)(void *,const struct mmi_phone_snapshot *);
 int (*request_mode4)(void *,const struct mmi_phone_snapshot *,struct mmi_mode_reply *);
 uint64_t (*now)(void *);
 void (*wait)(void *,unsigned);
};
enum mmi_phone_result { MMI_PHONE_NETWORK=0,MMI_PHONE_ABSENT=10,MMI_PHONE_IDENTITY=11,
 MMI_PHONE_OWNED=12,MMI_PHONE_CHANGED=13,MMI_PHONE_DENIED=14,MMI_PHONE_REQUEST=15,
 MMI_PHONE_TIMEOUT=16,MMI_PHONE_CLOCK=17,MMI_PHONE_QUERY=18,MMI_PHONE_LAYOUT=19,MMI_PHONE_FULL_SPEED=20 };
struct mmi_phone_run { unsigned requests,observations;int mutation_submitted,ambiguous_reply;struct mmi_phone_snapshot phone; };
/* At most one mode request. No reset, force claim, SET_CONFIGURATION or kill. */
int mmi_phone_mode4(const struct mmi_phone_ops *,unsigned,struct mmi_phone_run *);
static int identity(const struct mmi_phone_snapshot *a,const struct mmi_phone_snapshot *b){
 return a->serial_length&&a->serial_length<=sizeof a->serial&&a->serial_length==b->serial_length&&a->bcd==b->bcd&&!memcmp(a->serial,b->serial,a->serial_length);
}

#ifdef MMI_LIVE_NCM
static int same_network(const struct mmi_ncm_interface *a,const struct mmi_ncm_interface *b){
 return a->configuration==b->configuration && a->control==b->control && a->data==b->data &&
        a->alternate==b->alternate && a->data_protocol==b->data_protocol &&
        a->in_endpoint==b->in_endpoint && a->out_endpoint==b->out_endpoint &&
        a->in_packet==b->in_packet && a->out_packet==b->out_packet && a->mac_string==b->mac_string;
}

/* The first GET_CONFIGURATION after a mode change or selection can be
 * zero. Only observe here. Never select a configuration on an unbound
 * device or guess the configuration to restore. */
static int settle_configuration(const struct mmi_phone_ops *ops,
                                const struct mmi_phone_snapshot *anchor,
                                struct mmi_phone_snapshot *current,
                                const volatile sig_atomic_t *stop)
{
    struct mmi_phone_snapshot sample;
    uint64_t start, stamp;
    unsigned i;
    int rc;
    if (*stop || !anchor->network.configuration) return 45;
    if (current->configuration) return 0;
    start=ops->now(ops->context);
    if (!start) return MMI_PHONE_CLOCK;
    for (i=0;i<10 && !*stop;i++) {
        stamp=ops->now(ops->context);
        if (stamp<start) return MMI_PHONE_CLOCK;
        if (stamp-start>=5000u) break;
        if (stamp-start>4500u) ops->wait(ops->context,(unsigned)(5000u-(stamp-start)));
        else ops->wait(ops->context,500u);
        if (*stop) break;
        memset(&sample,0,sizeof sample);
        rc=ops->snapshot(ops->context,&sample);
        if (sample.phones>1) return MMI_PHONE_CHANGED;
        if (rc || !sample.phones) continue;
        if (sample.bus!=anchor->bus || !identity(anchor,&sample))
            return MMI_PHONE_CHANGED;
        if (!sample.configuration || !sample.network_present) continue;
        if (!same_network(&anchor->network,&sample.network) ||
            sample.network.usbmux_interface!=anchor->network.usbmux_interface)
            return MMI_PHONE_CHANGED;
        if (*stop) break;
        *current=sample;
        return 0;
    }
    return 45;
}
#endif
#endif
