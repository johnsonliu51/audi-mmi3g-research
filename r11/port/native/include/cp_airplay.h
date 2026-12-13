/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_AIRPLAY_H
#define CP_AIRPLAY_H
#include "cp_pairing.h"
#include "cp_auth.h"
#include "cp_plist.h"
struct cp_airplay;
struct cp_airplay_config {
    unsigned char seed[32];const unsigned char *identifier;size_t identifier_length;
    struct cp_pairing_store store;struct cp_identity_provider identity;
    const char *crypto_library;void *context;
    int (*send)(void *,const unsigned char *,size_t);
    /* Must return 1 ONLY for actual iAP2 AA05, never for local key validation. */
    int (*authorized)(void *);
    int (*info)(void *,struct cp_plist *response);
    /* Bind real ports before successful return; never supply dummy port values.
     * request/response borrow heap storage; no retention/reentrant API calls.
     * stream_key is available during setup for streamConnectionID. */
    int (*setup)(void *,struct cp_airplay *,const struct cp_plist *,struct cp_plist *response);
    int (*record)(void *);
    int (*stop_music)(void *,const struct cp_plist *);
    /* Idempotent bounded cleanup, called once on teardown/EOF/error/destroy. */
    void (*close)(void *);
};
struct cp_airplay *cp_airplay_create(const struct cp_airplay_config *,uint64_t now_ms);
int cp_airplay_feed(struct cp_airplay *,const unsigned char *,size_t,uint64_t);
int cp_airplay_tick(struct cp_airplay *,uint64_t);
int cp_airplay_eof(struct cp_airplay *);
int cp_airplay_stream_key(struct cp_airplay *,uint64_t,int from_phone,unsigned char out[32]);
int cp_airplay_event_keys(struct cp_airplay *,unsigned char read_key[32],unsigned char write_key[32]);
int cp_airplay_playing(struct cp_airplay *);
int cp_airplay_verified(const struct cp_airplay *);
void cp_airplay_destroy(struct cp_airplay *);
#endif
