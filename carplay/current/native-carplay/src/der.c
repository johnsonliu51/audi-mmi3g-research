/* SPDX-License-Identifier: GPL-3.0-only. Bounded DER, no recursive parser. */
#include "../include/cp_auth.h"
#include <string.h>
struct tlv { unsigned tag;const unsigned char *value;size_t length,total; };
static int read_tlv(const unsigned char *p,size_t length,struct tlv *t)
{
    size_t n,header=2,value=0,i;
    if (!p || length<2 || (p[0]&31)==31) return -1;
    n=p[1];
    if (n&128) {
        n&=127;if (!n || n>sizeof(size_t) || n>length-2 || p[2]==0) return -1;
        for (i=0;i<n;++i) { if (value>((size_t)-1)>>8) return -1;value=(value<<8)|p[2+i]; }
        if (value<128) return -1;header+=n;
    } else value=n;
    if (value>length-header) return -1;
    t->tag=p[0];t->value=p+header;t->length=value;t->total=header+value;return 0;
}
static int advance(const unsigned char **p,size_t *length,unsigned tag,struct tlv *t)
{
    if (read_tlv(*p,*length,t) || t->tag!=tag) return -1;
    *p+=t->total;*length-=t->total;return 0;
}
int cp_p7b_single_certificate(const unsigned char *data,size_t size,const unsigned char **certificate,size_t *length)
{
    static const unsigned char oid[]={0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x07,0x02};
    struct tlv t,cert;const unsigned char *p,*candidate;size_t left,candidate_length;
    if (!data || !certificate || !length || size>16384 || read_tlv(data,size,&t) || t.tag!=0x30 || t.total!=size) return -1;
    p=t.value;left=t.length;
    if (advance(&p,&left,6,&t) || t.length!=sizeof(oid) || memcmp(t.value,oid,sizeof(oid))) return -1;
    if (advance(&p,&left,0xa0,&t) || left || read_tlv(t.value,t.length,&cert) || cert.tag!=0x30 || cert.total!=t.length) return -1;
    p=cert.value;left=cert.length;
    if (advance(&p,&left,2,&t) || !t.length || t.length>4 || (t.value[0]&128)) return -1;
    if (advance(&p,&left,0x31,&t) || advance(&p,&left,0x30,&t) || advance(&p,&left,0xa0,&t)) return -1;
    if (read_tlv(t.value,t.length,&cert) || cert.tag!=0x30 || cert.total!=t.length) return -1;
    candidate=t.value;candidate_length=t.length;
    if (left && *p==0xa1 && advance(&p,&left,0xa1,&t)) return -1;
    if (advance(&p,&left,0x31,&t) || left) return -1;
    *certificate=candidate;*length=candidate_length;return 0;
}
int cp_ecdsa_der_to_raw(const unsigned char *data,size_t size,unsigned char out[64])
{
    static const unsigned char order[32]={0xff,0xff,0xff,0xff,0,0,0,0,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
        0xbc,0xe6,0xfa,0xad,0xa7,0x17,0x9e,0x84,0xf3,0xb9,0xca,0xc2,0xfc,0x63,0x25,0x51};
    struct tlv t;const unsigned char *p;size_t left,i,n;unsigned k,nonzero;
    unsigned char temporary[64];
    if (!out || read_tlv(data,size,&t) || t.tag!=0x30 || t.total!=size) return -1;
    p=t.value;left=t.length;memset(temporary,0,sizeof(temporary));
    for (k=0;k<2;++k) {
        const unsigned char *v;
        if (advance(&p,&left,2,&t) || !t.length || t.length>33 || (t.value[0]&128)) return -1;
        v=t.value;n=t.length;
        if (n>1 && !v[0]) { if (!(v[1]&128)) return -1;++v;--n; }
        if (n>32) return -1;
        nonzero=0;for (i=0;i<n;++i) nonzero|=v[i];if (!nonzero) return -1;
        memcpy(temporary+k*32+32-n,v,n);
        if (memcmp(temporary+k*32,order,32)>=0) return -1;
    }
    if (left) return -1;memcpy(out,temporary,sizeof(temporary));return 0;
}
