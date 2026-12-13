/* SPDX-License-Identifier: GPL-3.0-only. AirPlay pairing, distinct from Lockdown and MFi. */
#ifndef CP_PAIRING_H
#define CP_PAIRING_H
#include <stddef.h>
#include <stdint.h>
enum cp_pairing_mode { CP_PAIR_SETUP,CP_PAIR_VERIFY };
struct cp_pairing;
struct cp_pairing_store {
    void *context;
    int (*lookup)(void *,const unsigned char *id,size_t,unsigned char public_key[32]);
    int (*save)(void *,const unsigned char *id,size_t,const unsigned char public_key[32]);
};
/* seed is this accessory's locally generated Ed25519 identity, not an MFi key.
 * Store callbacks must be bounded and atomic; success means material retained.
 * A new instance is required for every control connection/handshake.
 * Uses RAND_bytes and constant-time OpenSSL modular exponentiation for SRP. */
struct cp_pairing *cp_pairing_create(enum cp_pairing_mode,const unsigned char seed[32],
    const unsigned char *id,size_t,const struct cp_pairing_store *,const char *crypto_library,uint64_t now_ms);
int cp_pairing_handle(struct cp_pairing *,const unsigned char *,size_t,unsigned char *,size_t,size_t *,uint64_t now_ms);
int cp_pairing_complete(const struct cp_pairing *);
/* Only after verified mode succeeds. Key directions are accessory read/write. */
int cp_pairing_keys(const struct cp_pairing *,unsigned char read_key[32],unsigned char write_key[32]);
/* Derive one screen/event DataStream key only after verified mode succeeds.
 * from_phone=1 means Output-Encryption-Key in the phone protocol. */
int cp_pairing_stream_key(const struct cp_pairing *,uint64_t connection_id,int from_phone,unsigned char key[32]);
int cp_pairing_event_keys(const struct cp_pairing *,unsigned char read_key[32],unsigned char write_key[32]);
void cp_pairing_destroy(struct cp_pairing *);
int cp_tlv8_get(const unsigned char *,size_t,unsigned type,unsigned char *,size_t,size_t *);
int cp_tlv8_append(unsigned char *,size_t,size_t *,unsigned type,const unsigned char *,size_t);
#endif
