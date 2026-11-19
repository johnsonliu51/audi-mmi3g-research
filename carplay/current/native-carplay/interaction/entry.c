/* SPDX-License-Identifier: GPL-3.0-only. No hardware I/O. */
#include "entry.h"
#include <string.h>
static int begin(struct cp_entry *p, uint64_t now, struct cp_entry_effect *e)
{
    if (!p || !e) return -1;
    memset(e,0,sizeof(*e));
    if (now<p->last) return -1;
    p->last=now;
    return 0;
}
static int emit(struct cp_entry *p, enum cp_entry_state state, unsigned actions,
                uint64_t timeout, struct cp_entry_effect *e)
{
    if (p->operation==UINT32_MAX) { p->state=CP_E_FAULT;return -1; }
    e->id=++p->operation;e->actions=actions;e->phone=p->phone;p->state=state;
    p->deadline=0;
    if (timeout)
        p->deadline=UINT64_MAX-p->last<timeout?UINT64_MAX:p->last+timeout;
    return 0;
}
static int restore(struct cp_entry *p, enum cp_entry_state after, int stop,
                   struct cp_entry_effect *e)
{
    p->pending_app=0;
    p->after_restore=after;p->stopping=!!stop;
    return emit(p,CP_E_RESTORE,CP_E_RESTORE_STOCK|(stop?CP_E_STOP_SESSION:0),5000,e);
}
static int retry(struct cp_entry *p, struct cp_entry_effect *e)
{ return emit(p,CP_E_BT_QUERY,CP_E_QUERY_BT,8000,e); }
static int request_entry(struct cp_entry *p, struct cp_entry_effect *e)
{
    if (!p->phone || p->state==CP_E_FAULT || p->desired) return 0;
    p->desired=1;
    if (p->state==CP_E_RESTORE) return 0;
    return retry(p,e);
}
static int open_pending_app(struct cp_entry *p, struct cp_entry_effect *e)
{
    unsigned app=p->pending_app;
    if (!app) return 0;
    p->pending_app=0;
    if (emit(p,CP_E_ACTIVE,app,0,e)) return -1;
    e->session_id=p->session_id;
    return 0;
}
static int current(struct cp_entry *p, uint32_t id)
{ return id && id==p->operation; }
static int expired(struct cp_entry *p, struct cp_entry_effect *e)
{
    if (!p->deadline || p->last<p->deadline) return 0;
    if (p->state==CP_E_RESTORE) {
        p->state=CP_E_FAULT;p->desired=0;p->pending_app=0;return -1;
    }
    p->desired=0;
    if (restore(p,CP_E_BLOCKED,1,e)) return -1;
    return 1;
}
void cp_entry_init(struct cp_entry *p, uint64_t now)
{ memset(p,0,sizeof(*p));p->last=now; }
int cp_entry_attach(struct cp_entry *p, uint64_t token, uint64_t now, struct cp_entry_effect *e)
{
    if (begin(p,now,e) || !token) return -1;
    if (p->phone==token) return 0;
    if (p->phone || p->state!=CP_E_IDLE) return -1;
    p->phone=token;p->desired=1;return retry(p,e);
}
int cp_entry_detach(struct cp_entry *p, uint64_t token, uint64_t now, struct cp_entry_effect *e)
{
    uint64_t old;
    if (begin(p,now,e) || !token) return -1;
    if (p->phone!=token) return 0;
    old=p->phone;p->phone=0;p->desired=0;p->ami=0;p->last_shortcut=0;
    /* Fault recovery is manual: do not turn an unconfirmed restoration into IDLE. */
    if (p->state==CP_E_FAULT) return -1;
    if (restore(p,CP_E_IDLE,1,e)) return -1;
    e->phone=old;return 0;
}
int cp_entry_bluetooth(struct cp_entry *p, uint32_t id, uint64_t connected,
                       int call, uint64_t now, struct cp_entry_effect *e)
{
    int rc;
    if (begin(p,now,e)) return -1;
    if (!current(p,id) || (p->state!=CP_E_BT_QUERY && p->state!=CP_E_BT_DOWN)) return 0;
    rc=expired(p,e);if (rc) return rc<0?-1:0;
    if (call) { p->desired=0;return restore(p,CP_E_BLOCKED,1,e); }
    if (connected==p->phone) {
        if (p->state==CP_E_BT_DOWN) return 0;
        return emit(p,CP_E_BT_DOWN,CP_E_DISCONNECT_BT,10000,e);
    }
    return emit(p,CP_E_AMI,CP_E_SELECT_AMI,8000,e);
}
int cp_entry_selected(struct cp_entry *p, uint32_t id, int ami, uint64_t now, struct cp_entry_effect *e)
{
    int rc;
    if (begin(p,now,e)) return -1;
    if (!current(p,id) || p->state!=CP_E_AMI) return 0;
    rc=expired(p,e);if (rc) return rc<0?-1:0;
    if (!ami) { p->desired=0;return restore(p,CP_E_BLOCKED,1,e); }
    p->ami=1;
    if (p->ready) return emit(p,CP_E_PRESENT,CP_E_PRESENT_SESSION,5000,e);
    p->session=1;rc=emit(p,CP_E_PREPARE,CP_E_PREPARE_SESSION,30000,e);
    if (!rc) p->session_id=e->id;
    return rc;
}
int cp_entry_prepared(struct cp_entry *p, uint32_t id, int auth, int frame,
                      uint64_t now, struct cp_entry_effect *e)
{
    int rc;
    if (begin(p,now,e)) return -1;
    if (!current(p,id) || p->state!=CP_E_PREPARE) return 0;
    rc=expired(p,e);if (rc) return rc<0?-1:0;
    if (!auth || !frame) { p->desired=0;return restore(p,CP_E_BLOCKED,1,e); }
    p->ready=1;return emit(p,CP_E_PRESENT,CP_E_PRESENT_SESSION,5000,e);
}
int cp_entry_completed(struct cp_entry *p, uint32_t id, int success, uint64_t now, struct cp_entry_effect *e)
{
    int rc;
    if (begin(p,now,e)) return -1;
    if (!current(p,id) || (p->state!=CP_E_PRESENT && p->state!=CP_E_RESTORE)) return 0;
    rc=expired(p,e);if (rc) return rc<0?-1:0;
    if (!success) {
        p->desired=0;p->pending_app=0;
        if (p->state==CP_E_RESTORE) { p->state=CP_E_FAULT;return -1; }
        return restore(p,CP_E_BLOCKED,1,e);
    }
    if (p->state==CP_E_PRESENT) {
        p->state=CP_E_ACTIVE;p->deadline=0;p->presented=1;
        return open_pending_app(p,e);
    }
    if (p->stopping) { p->session=p->ready=p->presented=0;p->session_id=0; }
    else if (!p->ready && p->session) return restore(p,CP_E_BLOCKED,1,e);
    p->state=p->after_restore;p->deadline=0;
    if (p->phone && p->desired) return retry(p,e);
    return 0;
}
static int yield_to_stock(struct cp_entry *p, struct cp_entry_effect *e)
{
    int rc;
    p->desired=0;p->ami=0;p->pending_app=0;
    if (!p->phone || p->state==CP_E_FAULT) return 0;
    rc=expired(p,e);if (rc) return rc<0?-1:0;
    if (p->state==CP_E_RESTORE || p->state==CP_E_PAUSED || p->state==CP_E_BLOCKED) return 0;
    return restore(p,CP_E_PAUSED,!p->ready,e);
}
int cp_entry_media(struct cp_entry *p, uint64_t press, uint64_t now, struct cp_entry_effect *e)
{
    if (begin(p,now,e) || !press) return -1;
    if (press<=p->last_press) return 0;
    p->last_press=press;p->last_shortcut=0;
    yield_to_stock(p,e);
    e->stock_page=CP_E_STOCK_MEDIA_SOURCES;
    return 0;
}
int cp_entry_carplay_chosen(struct cp_entry *p, uint64_t now, struct cp_entry_effect *e)
{
    int rc;
    if (begin(p,now,e)) return -1;
    if (!p->phone || p->state==CP_E_FAULT) return 0;
    rc=expired(p,e);if (rc) return rc<0?-1:0;
    p->pending_app=0;
    return request_entry(p,e);
}
int cp_entry_shortcut(struct cp_entry *p, enum cp_entry_action app, uint64_t press,
                      uint32_t supported_session, uint64_t now, struct cp_entry_effect *e)
{
    int rc;
    if (begin(p,now,e) || !press || (app!=CP_E_OPEN_APPLE_MAPS && app!=CP_E_OPEN_PHONE)) return -1;
    if (press<=p->last_press) return press==p->last_press && p->last_shortcut==(unsigned)app;
    p->last_press=press;p->last_shortcut=0;
    if (!p->phone || p->state==CP_E_FAULT) return 0;
    rc=expired(p,e);if (rc) return 0;
    if (!p->ready || !p->presented || !supported_session || supported_session!=p->session_id ||
        (p->state==CP_E_RESTORE && (p->stopping || p->after_restore!=CP_E_PAUSED))) {
        yield_to_stock(p,e);
        return 0;
    }
    p->pending_app=app;
    rc=p->state==CP_E_ACTIVE ? open_pending_app(p,e) : request_entry(p,e);
    if (rc) return -1;
    p->last_shortcut=app;
    return 1;
}
int cp_entry_stock_requested(struct cp_entry *p, uint64_t now, struct cp_entry_effect *e)
{
    if (begin(p,now,e)) return -1;
    return yield_to_stock(p,e);
}
int cp_entry_tick(struct cp_entry *p, uint64_t now, struct cp_entry_effect *e)
{
    int rc;
    if (begin(p,now,e)) return -1;
    if (p->state==CP_E_FAULT) return -1;
    rc=expired(p,e);return rc<0?-1:0;
}
int cp_entry_session_failed(struct cp_entry *p, uint32_t session_id, uint64_t now, struct cp_entry_effect *e)
{
    if (begin(p,now,e)) return -1;
    if (!p->phone || !session_id || session_id!=p->session_id || !p->session) return 0;
    p->desired=0;p->ready=0;p->pending_app=0;p->last_shortcut=0;
    if (p->state==CP_E_FAULT) return -1;
    /* During restore the adapter must finish its outstanding restoration first.
     * The remote failure must already quiesce output. STOP is still required:
     * leave session set so completion can schedule a second cleanup if needed. */
    if (p->state==CP_E_RESTORE) { p->after_restore=CP_E_BLOCKED;return 0; }
    return restore(p,CP_E_BLOCKED,1,e);
}
