/* SPDX-License-Identifier: GPL-3.0-only. DiPlay-inspired iAP2 MFi v3 exchange. */
#ifndef CP_AUTH_H
#define CP_AUTH_H
#include <stddef.h>
#include <stdint.h>

enum cp_auth_state { CP_AUTH_IDLE, CP_AUTH_WAIT_CERT, CP_AUTH_WAIT_CHALLENGE,
    CP_AUTH_WAIT_RESULT, CP_AUTH_SUCCEEDED, CP_AUTH_FAILED };
enum cp_auth_error { CP_AUTH_ARGUMENT=-1, CP_AUTH_ORDER=-2, CP_AUTH_MALFORMED=-3,
    CP_AUTH_PROVIDER=-4, CP_AUTH_SEND=-5, CP_AUTH_TIMEOUT=-6, CP_AUTH_REJECTED=-7,
    CP_AUTH_CLOCK=-8, CP_AUTH_CANCELLED=-9 };
struct cp_identity_provider {
    void *context;
    int (*certificate)(void *,unsigned char *,size_t,size_t *);
    int (*sign_digest)(void *,const unsigned char *,size_t,unsigned char *,size_t,size_t *);
};
struct cp_auth;
typedef int (*cp_auth_send)(void *,const unsigned char *,size_t);
struct cp_auth *cp_auth_create(const struct cp_identity_provider *,cp_auth_send,void *);
void cp_auth_destroy(struct cp_auth *);
int cp_auth_start(struct cp_auth *,uint64_t now_ms,uint32_t timeout_ms);
/* Complete CSM payload after iAP2 link framing. Calls are serialized/nonreentrant. */
int cp_auth_message(struct cp_auth *,uint16_t,const unsigned char *,size_t,uint64_t);
int cp_auth_tick(struct cp_auth *,uint64_t);
void cp_auth_cancel(struct cp_auth *);
enum cp_auth_state cp_auth_state(const struct cp_auth *);
int cp_auth_failure(const struct cp_auth *);
/* Standards-based helpers; no private key or crypto implementation included. */
int cp_p7b_single_certificate(const unsigned char *,size_t,const unsigned char **,size_t *);
int cp_ecdsa_der_to_raw(const unsigned char *,size_t,unsigned char out[64]);
#endif
