/* SPDX-License-Identifier: GPL-3.0-only. One authenticated control connection. */
#include "../include/cp_control_cipher.h"
#include "../vendor/monocypher/monocypher.h"
#include <stdlib.h>
#include <string.h>
#define CHUNK 16384u
struct cp_control_cipher { unsigned char read[32],write[32],rx[CHUNK+18],plain[CHUNK],tx[CHUNK+18];size_t used,needed;uint64_t in,out;cp_control_output decrypted,encrypted;void *context;int failed,ended; };
struct cp_control_cipher *cp_control_cipher_create(const unsigned char read[32],const unsigned char write[32],cp_control_output plaintext,cp_control_output encrypted,void *context)
{ struct cp_control_cipher *c;if (!read || !write || !plaintext || !encrypted) return NULL;c=calloc(1,sizeof(*c));if (!c) return NULL;memcpy(c->read,read,32);memcpy(c->write,write,32);c->decrypted=plaintext;c->encrypted=encrypted;c->context=context;c->needed=2;return c; }
void cp_control_cipher_destroy(struct cp_control_cipher *c) { if (c) { crypto_wipe(c,sizeof(*c));free(c); } }
static void nonce(unsigned char out[12],uint64_t counter)
{ unsigned i;memset(out,0,12);for (i=4;i<12;++i) { out[i]=(unsigned char)counter;counter>>=8; } }
int cp_control_cipher_feed(struct cp_control_cipher *c,const unsigned char *input,size_t length)
{
    size_t n,plain;unsigned char iv[12];crypto_aead_ctx aead;
    if (!c || (!input && length) || c->failed || c->ended) return -1;
    while (length) {
        n=c->needed-c->used;if (n>length) n=length;memcpy(c->rx+c->used,input,n);c->used+=n;input+=n;length-=n;
        if (c->used!=c->needed) continue;
        if (c->needed==2) { plain=(size_t)c->rx[0]+((size_t)c->rx[1]<<8);if (plain>CHUNK) goto failed;c->needed=plain+18;continue; }
        plain=c->needed-18;if (c->in==UINT64_MAX) goto failed;nonce(iv,c->in);crypto_aead_init_ietf(&aead,c->read,iv);
        if (crypto_aead_read(&aead,c->plain,c->rx+2+plain,c->rx,2,c->rx+2,plain)) { crypto_wipe(&aead,sizeof(aead));goto failed; }crypto_wipe(&aead,sizeof(aead));++c->in;
        if (c->decrypted(c->context,c->plain,plain)) goto failed;c->used=0;c->needed=2;
    }return 0;
failed:c->failed=1;return -1;
}
int cp_control_cipher_send(struct cp_control_cipher *c,const unsigned char *data,size_t length)
{
    size_t n;unsigned char iv[12];crypto_aead_ctx aead;
    if (!c || (!data && length) || c->failed || c->ended) return -1;
    do {
        n=length;if (n>CHUNK) n=CHUNK;if (c->out==UINT64_MAX) goto failed;
        c->tx[0]=(unsigned char)n;c->tx[1]=(unsigned char)(n>>8);nonce(iv,c->out);crypto_aead_init_ietf(&aead,c->write,iv);
        crypto_aead_write(&aead,c->tx+2,c->tx+2+n,c->tx,2,data,n);crypto_wipe(&aead,sizeof(aead));++c->out;
        if (c->encrypted(c->context,c->tx,n+18)) goto failed;
        if (n) data+=n;length-=n;
    } while (length);return 0;
failed:c->failed=1;return -1;
}
int cp_control_cipher_eof(struct cp_control_cipher *c)
{ if (!c || c->failed || c->ended) return -1;c->ended=1;return c->used?-1:0; }
