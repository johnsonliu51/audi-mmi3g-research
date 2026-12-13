/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#define MMI_LIVE_NCM 1
#include "phone_link.h"

struct fixture {
    uint64_t ms;
    unsigned calls, ready, slow;
    struct mmi_phone_snapshot sample;
};
static uint64_t clock_ms(void *ctx) { return ((struct fixture *)ctx)->ms; }
static void wait_ms(void *ctx,unsigned ms) { ((struct fixture *)ctx)->ms+=ms; }
static int snapshot(void *ctx,struct mmi_phone_snapshot *out)
{
    struct fixture *f=ctx;
    f->ms+=f->slow;
    if (++f->calls<f->ready) return f->calls==1?-1:0;
    *out=f->sample;
    return 0;
}
int main(void)
{
    struct fixture f={0};
    struct mmi_phone_ops ops={&f,snapshot,NULL,NULL,clock_ms,wait_ms};
    struct mmi_phone_snapshot anchor={0},current;
    volatile sig_atomic_t stop=0;
    anchor.phones=1;anchor.serial[0]=12;anchor.serial_length=1;
    anchor.network_present=1;anchor.network.configuration=6;
    f.ms=1;f.ready=3;f.sample=current=anchor;
    f.sample.generation=2;f.sample.configuration=1;
    assert(!settle_configuration(&ops,&anchor,&current,&stop));
    assert(current.configuration==1 && current.generation==2 && f.calls==3);
    assert(!settle_configuration(&ops,&anchor,&current,&stop) && f.calls==3);
    /* A second zero can follow selection. Retain the restoration anchor. */
    anchor=current;current.configuration=0;f.sample.configuration=6;
    assert(!settle_configuration(&ops,&anchor,&current,&stop));
    assert(current.configuration==6 && anchor.configuration==1);
    current.configuration=0;f.sample.configuration=0;f.calls=0;f.ready=1;f.ms=1;
    assert(settle_configuration(&ops,&anchor,&current,&stop)==45);
    assert(f.calls==10 && f.ms==5001 && !current.configuration);
    f.slow=2000;f.calls=0;
    assert(settle_configuration(&ops,&anchor,&current,&stop)==45 && f.calls==2);
    f.sample.configuration=6;f.sample.serial[0]++;
    assert(settle_configuration(&ops,&anchor,&current,&stop)==MMI_PHONE_CHANGED);
    f.sample=anchor;f.sample.bus++;
    assert(settle_configuration(&ops,&anchor,&current,&stop)==MMI_PHONE_CHANGED);
    f.sample=anchor;f.sample.phones=2;
    assert(settle_configuration(&ops,&anchor,&current,&stop)==MMI_PHONE_CHANGED);
    f.sample=anchor;f.sample.network.usbmux_interface++;
    assert(settle_configuration(&ops,&anchor,&current,&stop)==MMI_PHONE_CHANGED);
    f.sample=anchor;f.sample.network.in_endpoint++;
    assert(settle_configuration(&ops,&anchor,&current,&stop)==MMI_PHONE_CHANGED);
    stop=1;f.calls=0;
    assert(settle_configuration(&ops,&anchor,&current,&stop)==45 && !f.calls);
    assert(!current.configuration && anchor.configuration==1);
    return 0;
}
