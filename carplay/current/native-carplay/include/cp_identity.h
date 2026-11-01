/* SPDX-License-Identifier: GPL-3.0-only. No identity assets are bundled. */
#ifndef CP_IDENTITY_H
#define CP_IDENTITY_H
#include "cp_auth.h"
struct cp_soft_identity;
struct cp_soft_identity *cp_identity_open(const char *directory,const char *crypto_library,char *error,size_t capacity);
void cp_identity_close(struct cp_soft_identity *);
struct cp_identity_provider cp_identity_provider(struct cp_soft_identity *);
#endif
