/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_CONTROL_CIPHER_H
#define CP_CONTROL_CIPHER_H
#include <stddef.h>
struct cp_control_cipher;
typedef int (*cp_control_output)(void *,const unsigned char *,size_t);
struct cp_control_cipher *cp_control_cipher_create(const unsigned char read_key[32],const unsigned char write_key[32],cp_control_output plaintext,cp_control_output encrypted,void *);
int cp_control_cipher_feed(struct cp_control_cipher *,const unsigned char *,size_t);
int cp_control_cipher_send(struct cp_control_cipher *,const unsigned char *,size_t);
int cp_control_cipher_eof(struct cp_control_cipher *);
void cp_control_cipher_destroy(struct cp_control_cipher *);
#endif
