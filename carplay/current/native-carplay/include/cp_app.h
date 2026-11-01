/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_APP_H
#define CP_APP_H
#include <stdint.h>
enum cp_app_state { CP_APP_IDLE,CP_APP_WAIT_PHONE,CP_APP_STARTING,CP_APP_ACTIVE,CP_APP_BLOCKED,CP_APP_FAULT };
enum cp_app_resource { CP_APP_DISPLAY=1,CP_APP_AUDIO=2,CP_APP_INPUT=4 };
/* Backend operations are serialized, bounded, non-reentrant. Acquire must
 * either succeed completely or leave no ownership. Release failure is fatal.
 * start prepares a session without replacing the original iPod surface.
 * promote shows an already decoded frame only after all resources are owned.
 * Stop/release must restore saved original state, never terminate stock apps. */
struct cp_app_backend {
    void *context;
    int (*start)(void *,uint32_t generation);
    int (*stop)(void *,uint32_t generation);
    int (*acquire)(void *,enum cp_app_resource);
    int (*release)(void *,enum cp_app_resource);
    int (*promote)(void *,uint32_t generation);
};
struct cp_app {
    struct cp_app_backend backend;
    enum cp_app_state state;
    uint32_t generation;
    unsigned ami,phone,session,resources,authenticated,frame_ready;
    uint64_t last,deadline;
};
int cp_app_init(struct cp_app *,const struct cp_app_backend *,uint64_t);
int cp_app_source(struct cp_app *,int ami,uint64_t);
int cp_app_phone(struct cp_app *,int connected,uint64_t);
int cp_app_authenticated(struct cp_app *,uint32_t generation,uint64_t);
/* Called only after decoder confirms a decoded presentable first frame. */
int cp_app_first_frame(struct cp_app *,uint32_t generation,uint64_t);
int cp_app_failed(struct cp_app *,uint32_t generation,uint64_t);
int cp_app_focus_lost(struct cp_app *,uint64_t);
/* Explicit user reselect/retry only, never from a periodic level poll. */
int cp_app_retry(struct cp_app *,uint64_t);
int cp_app_tick(struct cp_app *,uint64_t);
int cp_app_shutdown(struct cp_app *,uint64_t);
#endif
