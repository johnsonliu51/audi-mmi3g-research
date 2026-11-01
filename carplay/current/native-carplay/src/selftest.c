/* SPDX-License-Identifier: GPL-3.0-only. Public deterministic TEST vectors only.
 * Expected X25519/ChaCha bytes independently checked using cryptography;
 * SHA512 vector is the standard digest of "abc". Not an MFi identity. */
#include "../include/cp_selftest.h"
#include "../include/cp_plist.h"
#include "../include/cp_rtsp.h"
#include "../vendor/monocypher/monocypher-ed25519.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static int hex(const unsigned char *bytes,size_t n,const char *expected)
{ static const char digits[]="0123456789abcdef";size_t i;for (i=0;i<n;++i) if (digits[bytes[i]>>4]!=expected[2*i] || digits[bytes[i]&15]!=expected[2*i+1]) return -1;return expected[2*n]?-1:0; }
static int rtsp(void *context,const struct cp_rtsp_request *r)
{ unsigned *count=context;if (strcmp(r->method,"OPTIONS") || strcmp(r->path,"*") || !r->has_cseq || r->cseq!=42 || r->length) return -1;++*count;return 0; }
int cp_selftest(void)
{
    static const char xml[]="<?xml version=\"1.0\"?><plist version=\"1.0\"><dict><key>width</key><integer>800</integer><key>height</key><integer>480</integer></dict></plist>";
    static const char request[]="OPTIONS * RTSP/1.0\r\nCSeq: 42\r\n\r\n";
    unsigned char seed[32],public[32],secret[64],signature[64],hash[64],nonce[12]={0},sealed[29],plain[13];
    crypto_aead_ctx aead;struct cp_plist *p=NULL,*q=NULL;struct cp_rtsp *parser=NULL;unsigned i,count=0;int id,rc=-1;size_t n;unsigned char binary[512];
    for (i=0;i<32;++i) seed[i]=(unsigned char)i;
    crypto_x25519_public_key(public,seed);
    if (hex(public,32,"8f40c5adb68f25624ae5b214ea767a6ec94d829d3d7b5e1ad1ba6f3e2138285f")) goto done;
    crypto_ed25519_key_pair(secret,public,seed);
    if (hex(public,32,"03a107bff3ce10be1d70dd18e74bc09967e4d6309ba50d5f1ddc8664125531b8")) goto done;
    crypto_ed25519_sign(signature,secret,(const unsigned char *)"abc",3);
    if (crypto_ed25519_check(signature,public,(const unsigned char *)"abc",3)) goto done;
    signature[0]^=1;if (!crypto_ed25519_check(signature,public,(const unsigned char *)"abc",3)) goto done;
    crypto_sha512(hash,(const unsigned char *)"abc",3);
    if (hex(hash,64,"ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f")) goto done;
    for (i=0;i<32;++i) seed[i]=(unsigned char)i;
    crypto_aead_init_ietf(&aead,seed,nonce);crypto_aead_write(&aead,sealed,sealed+13,(const unsigned char *)"header",6,(const unsigned char *)"MMI-self-test",13);
    if (hex(sealed,29,"55f50b1cde83cab73e153912db9148d53adc8ccde5881572b57a84c523")) goto done;
    crypto_aead_init_ietf(&aead,seed,nonce);if (crypto_aead_read(&aead,plain,sealed+13,(const unsigned char *)"header",6,sealed,13) || memcmp(plain,"MMI-self-test",13)) goto done;
    p=malloc(sizeof(*p));q=malloc(sizeof(*q));if (!p || !q || cp_plist_parse(p,(const unsigned char *)xml,sizeof(xml)-1) || cp_plist_binary(p,binary,sizeof(binary),&n) || cp_plist_parse(q,binary,n)) goto done;
    id=cp_plist_find(q,0,"width");if (id<0 || q->nodes[id].integer!=800) goto done;
    parser=cp_rtsp_create(rtsp,&count);if (!parser) goto done;
    for (i=0;i<sizeof(request)-1;++i) if (cp_rtsp_feed(parser,(const unsigned char *)request+i,1)) goto done;
    if (count!=1 || cp_rtsp_eof(parser)) goto done;rc=0;
done:
    crypto_wipe(secret,sizeof(secret));crypto_wipe(seed,sizeof(seed));crypto_wipe(&aead,sizeof(aead));cp_rtsp_destroy(parser);free(p);free(q);
    printf("portable_selftest=%s usb_tested=0 mmi_source_tested=0 decoder_tested=0\n",rc?"failed":"passed");return rc;
}
