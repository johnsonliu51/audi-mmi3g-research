/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_TLS_H
#define CP_TLS_H
#include "protocol/lockdown_channel.h"
struct cp_tls;
/* Dedicated USB Lockdown only. Identity is the locally generated pairing root,
 * separate from the MFi accessory identity. Like the referenced DiPlay engine,
 * peer certificate/hostname validation is not performed on this USB channel.
 * This API must NEVER be used for Internet sockets or arbitrary peer traffic.
 * Takes ownership of stream on valid invocation, including handshake failure.
 * PEM buffers stay caller-owned and are never logged. TLS >= 1.2 required. */
struct cp_tls *cp_tls_open(const mmi_ld_stream *,const unsigned char *root_key,size_t,
    const unsigned char *root_certificate,size_t,const char *ssl_library,const char *crypto_library,
    uint32_t timeout_ms,char *error,size_t error_capacity);
/* Returned wrapper is owned by cp_tls, valid until its close callback fires.
 * close erases/frees the TLS object and closes its underlying connection once. */
int cp_tls_stream(struct cp_tls *,mmi_ld_stream *);
#endif
