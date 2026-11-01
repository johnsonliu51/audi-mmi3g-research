/* TEST ONLY: scripted event transcripts; no MMI interfaces. */
#include "entry.h"
#include <assert.h>
#include <stdio.h>
static unsigned cases;
static struct cp_entry p;
static struct cp_entry_effect e;
static uint64_t now;
static void fresh(void) { now=1;cp_entry_init(&p,now); }
static void attach(void) {
    assert(!cp_entry_attach(&p,42,++now,&e));
    assert(e.actions==CP_E_QUERY_BT && e.phone==42);
}
static void selected(void) {
    assert(!cp_entry_selected(&p,e.id,1,++now,&e));
    assert(e.actions==CP_E_PREPARE_SESSION);
}
static void activate(void) {
    attach();assert(!cp_entry_bluetooth(&p,e.id,0,0,++now,&e));
    assert(e.actions==CP_E_SELECT_AMI);selected();
    assert(!cp_entry_prepared(&p,e.id,1,1,++now,&e));
    assert(e.actions==CP_E_PRESENT_SESSION && p.state!=CP_E_ACTIVE);
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));assert(p.state==CP_E_ACTIVE);
}
static void check(int condition,const char *name) {
    assert(condition);++cases;printf("PASS %s\n",name);
}
int main(void) {
    uint32_t old,op,sid;unsigned state;
    fresh();check(cp_entry_media(&p,1,++now,&e)==0 && !e.actions,"no_phone_media_passes_original");
    check(cp_entry_media(&p,1,++now,&e)==0 && !e.actions,"no_phone_hold_passes_original");
    check(cp_entry_attach(&p,0,++now,&e)==-1 && !e.actions,"charging_or_unknown_phone_not_attach");
    activate();check(p.state==CP_E_ACTIVE,"plug_in_queries_bt_selects_ami_then_auth_frame_and_present_ack");
    check(cp_entry_media(&p,2,++now,&e)==1 && e.actions==CP_E_RESTORE_STOCK,"media_restores_without_stopping_control_session");
    old=e.id;check(cp_entry_media(&p,2,++now,&e)==1 && !e.actions && !p.desired,"held_media_does_not_toggle_twice");
    assert(!cp_entry_completed(&p,old,1,++now,&e));
    check(p.state==CP_E_PAUSED && p.ready && p.session,"stock_ui_with_session_retained");
    assert(cp_entry_media(&p,3,++now,&e)==1);assert(!cp_entry_bluetooth(&p,e.id,0,0,++now,&e));
    assert(!cp_entry_selected(&p,e.id,1,++now,&e));
    check(e.actions==CP_E_PRESENT_SESSION,"second_media_reuses_ready_session_after_ami_confirmation");
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));
    assert(!cp_entry_detach(&p,42,++now,&e));
    check(e.actions==(CP_E_RESTORE_STOCK|CP_E_STOP_SESSION) && e.phone==42,"unplug_restores_and_stops_only_this_phone");
    check(cp_entry_media(&p,4,++now,&e)==0,"unplug_immediately_restores_original_key_routing");
    assert(!cp_entry_completed(&p,p.operation,1,++now,&e));check(p.state==CP_E_IDLE,"unplug_cleanup_ack_returns_idle");

    fresh();attach();old=e.id;assert(!cp_entry_bluetooth(&p,old,42,0,++now,&e));op=e.id;
    check(e.actions==CP_E_DISCONNECT_BT && e.phone==42,"same_phone_bt_disconnect_scoped_to_target");
    assert(!cp_entry_bluetooth(&p,op,42,0,++now,&e));check(!e.actions && p.state==CP_E_BT_DOWN,"waits_for_actual_bt_disconnect_not_request_ack");
    assert(!cp_entry_bluetooth(&p,old,0,0,++now,&e));check(!e.actions && p.state==CP_E_BT_DOWN,"stale_bt_snapshot_ignored");
    assert(!cp_entry_bluetooth(&p,op,0,0,++now,&e));check(e.actions==CP_E_SELECT_AMI,"bt_down_confirmation_allows_ami");
    fresh();attach();assert(!cp_entry_bluetooth(&p,e.id,99,0,++now,&e));check(e.actions==CP_E_SELECT_AMI,"other_phone_bt_never_disconnected");
    fresh();attach();assert(!cp_entry_bluetooth(&p,e.id,42,1,++now,&e));check(e.actions==(CP_E_RESTORE_STOCK|CP_E_STOP_SESSION) && !p.desired,"active_call_defers_auto_entry");
    fresh();attach();assert(!cp_entry_bluetooth(&p,e.id,42,0,++now,&e));now+=10000;
    assert(!cp_entry_tick(&p,now,&e));check(p.state==CP_E_RESTORE && e.actions==(CP_E_RESTORE_STOCK|CP_E_STOP_SESSION),"bt_timeout_restores_instead_of_retry_loop");
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));assert(!cp_entry_tick(&p,++now,&e));check(p.state==CP_E_BLOCKED && !e.actions,"blocked_does_not_auto_retry");

    fresh();attach();assert(!cp_entry_bluetooth(&p,e.id,0,0,++now,&e));
    assert(!cp_entry_selected(&p,e.id,0,++now,&e));check(p.state==CP_E_RESTORE && !p.session,"ami_selection_failure_never_starts_session");
    fresh();attach();assert(!cp_entry_bluetooth(&p,e.id,0,0,++now,&e));selected();
    assert(!cp_entry_prepared(&p,e.id,0,1,++now,&e));check(p.state==CP_E_RESTORE,"frame_without_auth_cannot_display");
    fresh();attach();assert(!cp_entry_bluetooth(&p,e.id,0,0,++now,&e));selected();
    assert(!cp_entry_prepared(&p,e.id,1,0,++now,&e));check(p.state==CP_E_RESTORE,"auth_without_frame_cannot_display");
    fresh();attach();assert(!cp_entry_bluetooth(&p,e.id,0,0,++now,&e));selected();old=e.id;
    assert(cp_entry_media(&p,1,++now,&e)==1);op=e.id;
    assert(!cp_entry_prepared(&p,old,1,1,++now,&e));check(!e.actions && p.state==CP_E_RESTORE,"late_first_frame_after_media_does_not_reappear");
    assert(!cp_entry_completed(&p,op,1,++now,&e));check(p.state==CP_E_PAUSED && !p.ready && !p.session,"cancelled_prepare_stopped_and_paused");
    fresh();activate();assert(cp_entry_media(&p,1,++now,&e)==1);old=e.id;
    assert(cp_entry_media(&p,2,++now,&e)==1);check(!e.actions && p.desired,"rapid_second_media_waits_for_restore");
    assert(!cp_entry_completed(&p,old,1,++now,&e));check(e.actions==CP_E_QUERY_BT,"queued_return_begins_only_after_restoration");
    fresh();activate();assert(!cp_entry_stock_requested(&p,++now,&e));check(e.actions==CP_E_RESTORE_STOCK && !p.desired,"nav_tel_other_source_preempts_carplay");
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));assert(!cp_entry_tick(&p,++now,&e));check(p.state==CP_E_PAUSED && !e.actions,"stock_choice_not_overridden_by_presence_poll");
    fresh();activate();assert(cp_entry_media(&p,1,++now,&e)==1);
    check(cp_entry_completed(&p,e.id,0,++now,&e)==-1 && p.state==CP_E_FAULT,"restore_failure_is_fault_not_success");
    check(cp_entry_media(&p,2,++now,&e)==0 && !e.actions,"fault_does_not_capture_original_media_key");
    check(cp_entry_detach(&p,42,++now,&e)==-1 && p.state==CP_E_FAULT,"unplug_does_not_hide_unrestored_fault");
    fresh();activate();assert(cp_entry_media(&p,1,++now,&e)==1);now+=5000;
    check(cp_entry_tick(&p,now,&e)==-1 && p.state==CP_E_FAULT,"restore_timeout_requires_recovery");
    fresh();attach();old=e.id;assert(!cp_entry_detach(&p,42,++now,&e));
    assert(!cp_entry_bluetooth(&p,old,0,0,++now,&e));check(!e.actions && !p.phone,"late_bt_after_unplug_cannot_select_ami");
    check(cp_entry_attach(&p,43,++now,&e)==-1,"replacement_waits_for_old_cleanup");
    assert(!cp_entry_completed(&p,p.operation,1,++now,&e));
    assert(!cp_entry_attach(&p,43,++now,&e));check(e.phone==43 && e.actions==CP_E_QUERY_BT,"replacement_phone_has_fresh_target");
    state=(unsigned)p.state;check(cp_entry_tick(&p,now-1,&e)==-1 && (unsigned)p.state==state && !e.actions,"clock_rollback_rejected");
    fresh();p.operation=UINT32_MAX;check(cp_entry_attach(&p,42,++now,&e)==-1 && p.state==CP_E_FAULT && !e.actions,"operation_id_never_wraps");
    fresh();activate();sid=p.session_id;assert(cp_entry_media(&p,1,++now,&e)==1);
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));
    assert(!cp_entry_session_failed(&p,sid,++now,&e));
    check(e.actions==(CP_E_RESTORE_STOCK|CP_E_STOP_SESSION) && !p.ready,"background_session_failure_invalidates_cached_frame");
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));
    check(p.state==CP_E_BLOCKED && !p.session,"background_failure_requires_explicit_retry");
    fresh();activate();sid=p.session_id;assert(cp_entry_media(&p,1,++now,&e)==1);old=e.id;
    assert(!cp_entry_session_failed(&p,sid,++now,&e));
    check(!e.actions && p.state==CP_E_RESTORE,"session_failure_does_not_overlap_pending_restore");
    assert(!cp_entry_completed(&p,old,1,++now,&e));
    check(e.actions==(CP_E_RESTORE_STOCK|CP_E_STOP_SESSION),"failed_session_stopped_after_original_restore_ack");
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));
    check(p.state==CP_E_BLOCKED && !p.session,"second_cleanup_finishes_session_failure");
    fresh();activate();assert(!cp_entry_session_failed(&p,p.session_id+1,++now,&e));
    check(!e.actions && p.state==CP_E_ACTIVE,"wrong_session_failure_cannot_stop_current_phone");
    printf("ENTRY_POLICY_CASES=%u\n",cases);return 0;
}
