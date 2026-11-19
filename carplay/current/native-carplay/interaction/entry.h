/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_ENTRY_H
#define CP_ENTRY_H
#include <stdint.h>
/* Portable HMI policy. Serialized calls, monotonic milliseconds.
 * Dispatch each effect once. Asynchronous completions carry its operation id. */
enum cp_entry_state {
    CP_E_IDLE, CP_E_BT_QUERY, CP_E_BT_DOWN, CP_E_AMI, CP_E_PREPARE,
    CP_E_PRESENT, CP_E_ACTIVE, CP_E_RESTORE, CP_E_PAUSED, CP_E_BLOCKED,
    CP_E_FAULT
};
enum cp_entry_action {
    CP_E_QUERY_BT=1, CP_E_DISCONNECT_BT=2, CP_E_SELECT_AMI=4,
    CP_E_PREPARE_SESSION=8, CP_E_PRESENT_SESSION=16,
    CP_E_RESTORE_STOCK=32, CP_E_STOP_SESSION=64,
    CP_E_OPEN_APPLE_MAPS=128, CP_E_OPEN_PHONE=256
};
enum cp_entry_stock_page { CP_E_STOCK_DEFAULT, CP_E_STOCK_MEDIA_SOURCES };
struct cp_entry_effect {
    uint32_t id, session_id;
    unsigned actions;
    uint64_t phone;
    enum cp_entry_stock_page stock_page;
};
struct cp_entry {
    enum cp_entry_state state, after_restore;
    uint64_t phone, last, deadline, last_press;
    uint32_t operation, session_id;
    unsigned desired, ready, session, presented, ami, stopping;
    unsigned pending_app, last_shortcut;
};
void cp_entry_init(struct cp_entry *, uint64_t now);
/* token is a verified attached iPhone identity, never a charging/cable event.
 * Do not attach a replacement until old detach cleanup has completed. */
int cp_entry_attach(struct cp_entry *, uint64_t token, uint64_t now, struct cp_entry_effect *);
int cp_entry_detach(struct cp_entry *, uint64_t token, uint64_t now, struct cp_entry_effect *);
/* BT snapshot must cover this phone's relevant HFP/A2DP links; zero means none.
 * Different-phone token is never disconnected. active_call defers startup. */
int cp_entry_bluetooth(struct cp_entry *, uint32_t id, uint64_t connected_phone,
                       int active_call, uint64_t now, struct cp_entry_effect *);
int cp_entry_selected(struct cp_entry *, uint32_t id, int ami, uint64_t now, struct cp_entry_effect *);
/* Success requires both real authentication and a decoded presentable frame. */
int cp_entry_prepared(struct cp_entry *, uint32_t id, int authenticated, int frame,
                      uint64_t now, struct cp_entry_effect *);
/* PRESENT success means snapshot + display/audio/input acquisition + visible ack.
 * RESTORE success means stock visibility + audio/input restored and STOP, if
 * requested, completed. Quiesce render/audio before releasing; keeping session
 * means control connection only, never background output to released resources. */
int cp_entry_completed(struct cp_entry *, uint32_t id, int success, uint64_t now, struct cp_entry_effect *);
/* Keys share a strictly increasing down-edge id; repeat notifications reuse it.
 * 0 routes the physical edge to the factory HMI, 1 consumes it, -1 is an error.
 * MEDIA always routes to stock. stock_page is the destination of that one
 * native dispatch, not another key to send. Honor it after yielding the screen. */
int cp_entry_media(struct cp_entry *, uint64_t press, uint64_t now, struct cp_entry_effect *);
/* User selected the CarPlay item in the factory menu. The subsequent confirmed
 * AMI source notification belongs to cp_entry_selected, not this function. */
int cp_entry_carplay_chosen(struct cp_entry *, uint64_t now, struct cp_entry_effect *);
/* NAV requests OPEN_APPLE_MAPS; TEL requests OPEN_PHONE. supported_session is
 * the PREPARE id for which the adapter supports that exact destination, or 0.
 * An app effect identifies the phone and session; it does not confirm app UI. */
int cp_entry_shortcut(struct cp_entry *, enum cp_entry_action app, uint64_t press,
                      uint32_t supported_session, uint64_t now, struct cp_entry_effect *);
/* Explicit stock selection or factory resource preemption. */
int cp_entry_stock_requested(struct cp_entry *, uint64_t now, struct cp_entry_effect *);
/* Transport failure/remote session close, including while original UI is shown.
 * session_id is the PREPARE effect id, not the current presentation operation. */
int cp_entry_session_failed(struct cp_entry *, uint32_t session_id, uint64_t now, struct cp_entry_effect *);
int cp_entry_tick(struct cp_entry *, uint64_t now, struct cp_entry_effect *);
#endif
