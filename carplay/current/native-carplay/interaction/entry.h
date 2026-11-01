/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_ENTRY_H
#define CP_ENTRY_H
#include <stdint.h>
/* Experimental policy only. Not linked into the released 0.4 receiver.
 * Serialized calls; monotonic milliseconds. Dispatch each returned effect once.
 * All completions must carry its id. No firmware key codes/IPC are guessed here. */
enum cp_entry_state {
    CP_E_IDLE, CP_E_BT_QUERY, CP_E_BT_DOWN, CP_E_AMI, CP_E_PREPARE,
    CP_E_PRESENT, CP_E_ACTIVE, CP_E_RESTORE, CP_E_PAUSED, CP_E_BLOCKED,
    CP_E_FAULT
};
enum cp_entry_action {
    CP_E_QUERY_BT=1, CP_E_DISCONNECT_BT=2, CP_E_SELECT_AMI=4,
    CP_E_PREPARE_SESSION=8, CP_E_PRESENT_SESSION=16,
    CP_E_RESTORE_STOCK=32, CP_E_STOP_SESSION=64
};
struct cp_entry_effect { uint32_t id; unsigned actions; uint64_t phone; };
struct cp_entry {
    enum cp_entry_state state, after_restore;
    uint64_t phone, last, deadline, last_press;
    uint32_t operation, session_id;
    unsigned desired, ready, session, ami, stopping;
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
/* Returns 0: pass original physical key edge; 1: consume; -1: invalid input.
 * press is a normalized, strictly increasing physical down-edge id. */
int cp_entry_media(struct cp_entry *, uint64_t press, uint64_t now, struct cp_entry_effect *);
/* NAV/TEL/resource preemption or explicit other-source selection: restore stock.
 * Adapter must still deliver priority stock events. No synthetic MEDIA replay. */
int cp_entry_stock_requested(struct cp_entry *, uint64_t now, struct cp_entry_effect *);
/* Transport failure/remote session close, including while original UI is shown.
 * session_id is the PREPARE effect id, not the current presentation operation. */
int cp_entry_session_failed(struct cp_entry *, uint32_t session_id, uint64_t now, struct cp_entry_effect *);
int cp_entry_tick(struct cp_entry *, uint64_t now, struct cp_entry_effect *);
#endif
