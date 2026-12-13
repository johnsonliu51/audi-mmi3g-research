/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_LOCKDOWN_H
#define CP_LOCKDOWN_H
#include "cp_plist.h"
#include "cp_phone.h"
enum cp_ld_result { CP_LD_OK=0,CP_LD_PENDING=1,CP_LD_DENIED=2,CP_LD_LOCKED=3,CP_LD_REMOTE=-20,CP_LD_MALFORMED=-21 };
int cp_ld_request(mmi_ld_channel *,const struct cp_plist *,struct cp_plist *,uint32_t timeout);
int cp_ld_set_host_buid(mmi_ld_channel *,const unsigned char *,size_t,struct cp_plist *,uint32_t);
int cp_ld_get_value(mmi_ld_channel *,const char *key,struct cp_plist *response,uint32_t timeout);
int cp_ld_product_type(mmi_ld_channel *,char model[33],uint32_t timeout);
/* Exactly one Pair attempt; pending requires a new connection and a bounded
 * retry in the caller. Never retries a refusal and never logs credentials. */
int cp_ld_pair(mmi_ld_channel *,const struct cp_plist *public_pair_record,struct cp_plist *response,uint32_t);
/* Checks the actual phone public key before transmitting pairing identity.
 * One fresh connection, one optional Pair attempt; caller owns retry policy. */
int cp_phone_pair_check(struct cp_phone *,const struct cp_plist *,int enroll);
/* Pair response budget only; does not change device consent or validation. */
int cp_phone_pair_check_wait(struct cp_phone *,const struct cp_plist *,int enroll,uint32_t pair_wait_ms);
struct cp_carkit;
/* Pair record fields: HostID, SystemBUID, RootPrivateKey, RootCertificate.
 * No MFi identity needed to open Lockdown; MFi occurs later over iAP2.
 * Caller owns phone and pair record. Returned stream owns the carkit object,
 * service and secure Lockdown channel; keeps session alive until close. */
int cp_carkit_open(struct cp_phone *,const struct cp_plist *private_pair_record,
    const char *ssl_library,const char *crypto_library,mmi_ld_stream *,char *error,size_t);
#endif
