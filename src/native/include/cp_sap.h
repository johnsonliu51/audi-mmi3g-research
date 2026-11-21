/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_SAP_H
#define CP_SAP_H
#include "cp_auth.h"
/* AirPlay /auth-setup v1, MFi protocol v3 only. Request: 01 + X25519 pubkey.
 * A fresh ephemeral secret is generated using libcrypto RAND_bytes per call.
 * Does not itself establish control encryption or assert phone acceptance.
 * Output remains untouched on failure. No input/output/provider overlap. */
int cp_sap_respond(const struct cp_identity_provider *,const char *crypto_library,
    const unsigned char *request,size_t,unsigned char *response,size_t,size_t *written);
#endif
