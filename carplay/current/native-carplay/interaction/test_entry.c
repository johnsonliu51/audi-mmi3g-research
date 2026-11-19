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
static uint32_t acknowledge_ami(void) {
    assert(e.actions==CP_E_QUERY_BT);
    assert(!cp_entry_bluetooth(&p,e.id,0,0,++now,&e));
    assert(e.actions==CP_E_SELECT_AMI);
    assert(!cp_entry_selected(&p,e.id,1,++now,&e));
    assert(e.actions==CP_E_PRESENT_SESSION);
    return e.id;
}
int main(void) {
    uint32_t old,op,sid;unsigned state;
    fresh();check(cp_entry_media(&p,1,++now,&e)==0 && !e.actions && e.stock_page==CP_E_STOCK_MEDIA_SOURCES,
                  "no_phone_media_requests_factory_source_menu");
    check(cp_entry_media(&p,1,++now,&e)==0 && !e.actions && !e.stock_page,"no_phone_hold_passes_original_once");
    check(cp_entry_attach(&p,0,++now,&e)==-1 && !e.actions,"charging_or_unknown_phone_not_attach");
    activate();check(p.state==CP_E_ACTIVE,"plug_in_queries_bt_selects_ami_then_auth_frame_and_present_ack");
    check(cp_entry_media(&p,2,++now,&e)==0 && e.stock_page==CP_E_STOCK_MEDIA_SOURCES &&
          e.actions==CP_E_RESTORE_STOCK,"media_routes_to_stock_sources_and_releases_display");
    old=e.id;check(cp_entry_media(&p,2,++now,&e)==0 && !e.actions && !e.stock_page && !p.desired,
                   "held_media_does_not_repeat_navigation_or_restore");
    assert(!cp_entry_completed(&p,old,1,++now,&e));
    check(p.state==CP_E_PAUSED && p.ready && p.session,"stock_ui_with_session_retained");
    check(cp_entry_media(&p,3,++now,&e)==0 && e.stock_page==CP_E_STOCK_MEDIA_SOURCES &&
          !e.actions && !p.desired && p.state==CP_E_PAUSED,"second_media_stays_in_factory_source_menu");
    assert(!cp_entry_carplay_chosen(&p,++now,&e));op=e.id;
    check(e.actions==CP_E_QUERY_BT,"choosing_carplay_item_enters_carplay");
    assert(!cp_entry_carplay_chosen(&p,++now,&e));
    check(!e.actions && p.operation==op,"duplicate_menu_selection_does_not_restart_entry");
    assert(!cp_entry_bluetooth(&p,op,0,0,++now,&e));
    assert(!cp_entry_selected(&p,e.id,1,++now,&e));
    check(e.actions==CP_E_PRESENT_SESSION,"menu_selection_reuses_session_after_ami_confirmation");
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));
    check(!e.actions,"plain_menu_selection_has_no_app_shortcut");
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
    assert(cp_entry_media(&p,1,++now,&e)==0);op=e.id;
    assert(!cp_entry_prepared(&p,old,1,1,++now,&e));check(!e.actions && p.state==CP_E_RESTORE,"late_first_frame_after_media_does_not_reappear");
    assert(!cp_entry_completed(&p,op,1,++now,&e));check(p.state==CP_E_PAUSED && !p.ready && !p.session,"cancelled_prepare_stopped_and_paused");
    fresh();activate();assert(cp_entry_media(&p,1,++now,&e)==0);old=e.id;
    assert(cp_entry_media(&p,2,++now,&e)==0);check(!e.actions && !p.desired && e.stock_page==CP_E_STOCK_MEDIA_SOURCES,
                                                    "rapid_second_media_keeps_native_menu");
    assert(!cp_entry_carplay_chosen(&p,++now,&e));check(!e.actions && p.desired,"menu_choice_waits_for_restore");
    assert(!cp_entry_completed(&p,old,1,++now,&e));check(e.actions==CP_E_QUERY_BT,"queued_menu_choice_enters_after_restore");
    fresh();activate();assert(!cp_entry_stock_requested(&p,++now,&e));check(e.actions==CP_E_RESTORE_STOCK && !p.desired,"other_factory_source_preempts_carplay");
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));assert(!cp_entry_tick(&p,++now,&e));check(p.state==CP_E_PAUSED && !e.actions,"stock_choice_not_overridden_by_presence_poll");
    fresh();activate();assert(cp_entry_media(&p,1,++now,&e)==0);
    check(cp_entry_completed(&p,e.id,0,++now,&e)==-1 && p.state==CP_E_FAULT,"restore_failure_is_fault_not_success");
    check(cp_entry_media(&p,2,++now,&e)==0 && !e.actions,"fault_does_not_capture_original_media_key");
    check(cp_entry_detach(&p,42,++now,&e)==-1 && p.state==CP_E_FAULT,"unplug_does_not_hide_unrestored_fault");
    fresh();activate();assert(cp_entry_media(&p,1,++now,&e)==0);now+=5000;
    check(cp_entry_tick(&p,now,&e)==-1 && p.state==CP_E_FAULT,"restore_timeout_requires_recovery");
    fresh();attach();old=e.id;assert(!cp_entry_detach(&p,42,++now,&e));
    assert(!cp_entry_bluetooth(&p,old,0,0,++now,&e));check(!e.actions && !p.phone,"late_bt_after_unplug_cannot_select_ami");
    check(cp_entry_attach(&p,43,++now,&e)==-1,"replacement_waits_for_old_cleanup");
    assert(!cp_entry_completed(&p,p.operation,1,++now,&e));
    assert(!cp_entry_attach(&p,43,++now,&e));check(e.phone==43 && e.actions==CP_E_QUERY_BT,"replacement_phone_has_fresh_target");
    state=(unsigned)p.state;check(cp_entry_tick(&p,now-1,&e)==-1 && (unsigned)p.state==state && !e.actions,"clock_rollback_rejected");
    fresh();p.operation=UINT32_MAX;check(cp_entry_attach(&p,42,++now,&e)==-1 && p.state==CP_E_FAULT && !e.actions,"operation_id_never_wraps");
    fresh();activate();sid=p.session_id;assert(cp_entry_media(&p,1,++now,&e)==0);
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));
    assert(!cp_entry_session_failed(&p,sid,++now,&e));
    check(e.actions==(CP_E_RESTORE_STOCK|CP_E_STOP_SESSION) && !p.ready,"background_session_failure_invalidates_cached_frame");
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));
    check(p.state==CP_E_BLOCKED && !p.session,"background_failure_requires_explicit_retry");
    fresh();activate();sid=p.session_id;assert(cp_entry_media(&p,1,++now,&e)==0);old=e.id;
    assert(!cp_entry_session_failed(&p,sid,++now,&e));
    check(!e.actions && p.state==CP_E_RESTORE,"session_failure_does_not_overlap_pending_restore");
    assert(!cp_entry_completed(&p,old,1,++now,&e));
    check(e.actions==(CP_E_RESTORE_STOCK|CP_E_STOP_SESSION),"failed_session_stopped_after_original_restore_ack");
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));
    check(p.state==CP_E_BLOCKED && !p.session,"second_cleanup_finishes_session_failure");
    fresh();activate();assert(!cp_entry_session_failed(&p,p.session_id+1,++now,&e));
    check(!e.actions && p.state==CP_E_ACTIVE,"wrong_session_failure_cannot_stop_current_phone");

    fresh();
    check(!cp_entry_carplay_chosen(&p,++now,&e) && !e.actions && p.state==CP_E_IDLE,
          "carplay_menu_with_no_phone_stays_stock");
    check(cp_entry_shortcut(&p,CP_E_OPEN_APPLE_MAPS,1,0,++now,&e)==0 && !e.actions,"nav_without_session_is_factory_nav");
    check(cp_entry_shortcut(&p,CP_E_OPEN_PHONE,2,0,++now,&e)==0 && !e.actions,"tel_without_session_is_factory_tel");
    attach();assert(!cp_entry_bluetooth(&p,e.id,0,0,++now,&e));selected();
    assert(!cp_entry_prepared(&p,e.id,1,1,++now,&e));old=e.id;
    check(cp_entry_shortcut(&p,CP_E_OPEN_PHONE,3,p.session_id,++now,&e)==0 && e.actions==CP_E_RESTORE_STOCK,
          "before_first_visible_session_tel_opens_factory");
    assert(!cp_entry_completed(&p,old,1,++now,&e));
    check(!e.actions && p.state==CP_E_RESTORE,"late_first_presentation_cannot_open_phone");

    fresh();activate();sid=p.session_id;
    check(cp_entry_shortcut(&p,CP_E_OPEN_APPLE_MAPS,1,sid,++now,&e)==1 &&
          e.actions==CP_E_OPEN_APPLE_MAPS && e.phone==42 && e.session_id==sid,"active_nav_targets_apple_maps_on_current_phone");
    op=e.id;
    check(cp_entry_shortcut(&p,CP_E_OPEN_APPLE_MAPS,1,sid,++now,&e)==1 && !e.actions,
          "held_nav_does_not_reopen_maps_or_leak_to_stock");
    check(cp_entry_shortcut(&p,CP_E_OPEN_PHONE,2,sid,++now,&e)==1 && e.actions==CP_E_OPEN_PHONE &&
          e.phone==42 && e.session_id==sid && e.id!=op,"active_tel_requests_phone_ui_once");
    now+=30000;
    check(!cp_entry_tick(&p,now,&e) && !e.actions && p.state==CP_E_ACTIVE,"app_request_does_not_expire_session");
    check(cp_entry_shortcut(&p,CP_E_OPEN_APPLE_MAPS,3,0,++now,&e)==0 && e.actions==CP_E_RESTORE_STOCK,
          "unsupported_apple_maps_keeps_native_nav");
    assert(!cp_entry_completed(&p,e.id,1,++now,&e));
    check(cp_entry_shortcut(&p,CP_E_OPEN_PHONE,4,sid+1,++now,&e)==0 && !e.actions && !p.desired,
          "obsolete_session_capability_keeps_native_tel");

    fresh();activate();sid=p.session_id;
    assert(!cp_entry_media(&p,1,++now,&e));old=e.id;
    check(cp_entry_shortcut(&p,CP_E_OPEN_APPLE_MAPS,2,sid,++now,&e)==1 && !e.actions && p.desired,
          "nav_while_leaving_carplay_waits_for_stock_restore");
    assert(!cp_entry_completed(&p,old,1,++now,&e));old=acknowledge_ami();
    check(cp_entry_shortcut(&p,CP_E_OPEN_PHONE,3,sid,++now,&e)==1 && !e.actions && p.operation==old,
          "latest_shortcut_wins_while_waiting_for_foreground");
    assert(!cp_entry_completed(&p,old,1,++now,&e));
    check(e.actions==CP_E_OPEN_PHONE && e.session_id==sid && !p.pending_app,"tel_opens_once_after_visible_ack");
    assert(!cp_entry_completed(&p,old,1,++now,&e));check(!e.actions,"duplicate_visible_ack_cannot_launch_twice");
    assert(!cp_entry_media(&p,4,++now,&e));assert(!cp_entry_completed(&p,e.id,1,++now,&e));
    check(cp_entry_shortcut(&p,CP_E_OPEN_APPLE_MAPS,5,sid,++now,&e)==1 && e.actions==CP_E_QUERY_BT,
          "nav_can_resume_retained_session_from_stock_menu");
    old=acknowledge_ami();assert(!cp_entry_completed(&p,old,1,++now,&e));
    check(e.actions==CP_E_OPEN_APPLE_MAPS && e.session_id==sid,"nav_from_stock_opens_apple_maps_after_visible_ack");

    assert(!cp_entry_media(&p,6,++now,&e));old=e.id;
    assert(cp_entry_shortcut(&p,CP_E_OPEN_APPLE_MAPS,7,sid,++now,&e)==1);
    assert(!cp_entry_media(&p,8,++now,&e));
    check(e.stock_page==CP_E_STOCK_MEDIA_SOURCES && !p.desired && !p.pending_app,"media_cancels_queued_maps");
    assert(!cp_entry_completed(&p,old,1,++now,&e));check(!e.actions && p.state==CP_E_PAUSED,"media_remains_in_stock_after_queued_nav");
    assert(cp_entry_shortcut(&p,CP_E_OPEN_PHONE,9,sid,++now,&e)==1);old=acknowledge_ami();
    assert(!cp_entry_session_failed(&p,sid,++now,&e));op=e.id;
    assert(!cp_entry_completed(&p,old,1,++now,&e));
    check(!e.actions && !p.pending_app,"disconnected_session_cannot_deliver_queued_phone");
    assert(!cp_entry_completed(&p,op,1,++now,&e));
    check(cp_entry_shortcut(&p,CP_E_OPEN_PHONE,10,sid,++now,&e)==0 && !e.actions,
          "failed_session_returns_tel_to_factory");

    fresh();activate();sid=p.session_id;
    assert(!cp_entry_media(&p,1,++now,&e));assert(!cp_entry_completed(&p,e.id,1,++now,&e));
    assert(cp_entry_shortcut(&p,CP_E_OPEN_APPLE_MAPS,2,sid,++now,&e)==1);old=acknowledge_ami();
    assert(!cp_entry_detach(&p,42,++now,&e));op=e.id;
    assert(!cp_entry_session_failed(&p,sid,++now,&e));assert(!cp_entry_completed(&p,old,1,++now,&e));
    check(!e.actions && !p.pending_app,"unplug_cancels_maps_even_with_late_callbacks");
    assert(!cp_entry_completed(&p,op,1,++now,&e));check(p.state==CP_E_IDLE && !p.session_id,"unplug_clears_old_app_session");
    printf("ENTRY_POLICY_CASES=%u\n",cases);return 0;
}
