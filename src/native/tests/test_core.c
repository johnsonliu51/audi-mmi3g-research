/* Synthetic peers and identities only. Never a phone-acceptance test. */
#include "../include/cp_auth.h"
#include "../include/cp_identity.h"
#include "protocol/iap2_csm.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct fixture { int cert_fail,sign_fail,send_fail,short_signature;unsigned sends;unsigned char last[17000];size_t length; };
static int cert(void *c,unsigned char *out,size_t capacity,size_t *length)
{ struct fixture *f=c;if (f->cert_fail || capacity<4) return -1;memcpy(out,"TEST",4);*length=4;return 0; }
static int sign_digest(void *c,const unsigned char *p,size_t n,unsigned char *out,size_t capacity,size_t *length)
{ struct fixture *f=c;assert(p && n==32 && capacity>=64);if (f->sign_fail) return -1;memset(out,1,64);*length=f->short_signature?63:64;return 0; }
static int send_frame(void *c,const unsigned char *p,size_t n)
{ struct fixture *f=c;if (f->send_fail) return -1;assert(n<=sizeof(f->last));memcpy(f->last,p,n);f->length=n;++f->sends;return 0; }
static struct cp_auth *create(struct fixture *f)
{ struct cp_identity_provider p;memset(f,0,sizeof(*f));p.context=f;p.certificate=cert;p.sign_digest=sign_digest;return cp_auth_create(&p,send_frame,f); }
static size_t challenge(unsigned char *body,size_t n)
{ unsigned char value[64];memset(value,0x42,sizeof(value));return mmi_csm_param_encode(body,128,0,value,n); }
static void delivered(void *context,uint16_t id,const uint8_t *p,size_t n)
{ assert(cp_auth_message(context,id,p,n,102)==0); }
static unsigned state_tests(void)
{
    struct fixture f;struct cp_auth *a;unsigned count=0,i;unsigned char body[128],frame[256];size_t n;
    a=create(&f);assert(a);assert(cp_auth_start(a,100,1000)==0);
    assert(cp_auth_message(a,0xaa00,NULL,0,101)==0 && f.sends==1 && f.last[4]==0xaa && f.last[5]==1);
    n=challenge(body,32);assert(cp_auth_message(a,0xaa02,body,n,102)==0 && f.sends==2 && f.last[5]==3 && f.length==74);
    assert(cp_auth_state(a)==CP_AUTH_WAIT_RESULT);
    assert(cp_auth_message(a,0xaa05,NULL,0,103)==0 && cp_auth_state(a)==CP_AUTH_SUCCEEDED);cp_auth_destroy(a);++count;
#define NEW() a=create(&f);assert(a);assert(cp_auth_start(a,100,1000)==0)
#define END() cp_auth_destroy(a);++count
    NEW();assert(cp_auth_message(a,0xaa02,body,n,101)==CP_AUTH_ORDER);END();
    NEW();assert(cp_auth_message(a,0xaa05,NULL,0,101)==CP_AUTH_ORDER);END();
    NEW();assert(cp_auth_tick(a,1100)==CP_AUTH_TIMEOUT);END();
    NEW();assert(cp_auth_tick(a,99)==CP_AUTH_CLOCK);END();
    NEW();assert(cp_auth_message(a,0xaa04,NULL,0,101)==CP_AUTH_REJECTED);END();
    NEW();assert(cp_auth_message(a,1234,NULL,0,101)==CP_AUTH_ORDER);END();
    NEW();assert(!cp_auth_message(a,0xaa00,NULL,0,101));memcpy(body+n,body,n);
    assert(cp_auth_message(a,0xaa02,body,n*2,102)==CP_AUTH_MALFORMED);END();
    NEW();assert(!cp_auth_message(a,0xaa00,NULL,0,101));body[0]=0;body[1]=3;
    assert(cp_auth_message(a,0xaa02,body,4,102)==CP_AUTH_MALFORMED);END();
    NEW();assert(!cp_auth_message(a,0xaa00,NULL,0,101));n=challenge(body,31);
    assert(cp_auth_message(a,0xaa02,body,n,102)==CP_AUTH_MALFORMED);END();
    a=create(&f);f.cert_fail=1;assert(cp_auth_start(a,100,1000)==CP_AUTH_PROVIDER);END();
    NEW();f.sign_fail=1;assert(!cp_auth_message(a,0xaa00,NULL,0,101));n=challenge(body,32);
    assert(cp_auth_message(a,0xaa02,body,n,102)==CP_AUTH_PROVIDER);END();
    NEW();f.send_fail=1;assert(cp_auth_message(a,0xaa00,NULL,0,101)==CP_AUTH_SEND);END();
    NEW();for (i=0;i<16;++i) assert(!cp_auth_message(a,0xaa00,NULL,0,101));
    assert(cp_auth_message(a,0xaa00,NULL,0,102)==CP_AUTH_ORDER);END();
    NEW();cp_auth_cancel(a);assert(cp_auth_state(a)==CP_AUTH_FAILED && cp_auth_failure(a)==CP_AUTH_CANCELLED);END();
    NEW();assert(cp_auth_start(a,101,1000)==CP_AUTH_ORDER);assert(cp_auth_state(a)==CP_AUTH_WAIT_CERT);END();
    NEW();assert(cp_auth_tick(a,1100)==CP_AUTH_TIMEOUT);assert(cp_auth_message(a,0xaa00,NULL,0,100)==CP_AUTH_TIMEOUT && f.sends==0);END();
    NEW();f.short_signature=1;assert(!cp_auth_message(a,0xaa00,NULL,0,101));n=challenge(body,32);
    assert(cp_auth_message(a,0xaa02,body,n,102)==CP_AUTH_PROVIDER);END();
    NEW();{
        mmi_csm_parser parser;uint8_t *storage=malloc(MMI_CSM_MAX_FRAME);assert(storage);
        assert(!mmi_csm_init(&parser,storage,MMI_CSM_MAX_FRAME));n=mmi_csm_encode(frame,sizeof(frame),0xaa00,NULL,0);
        for (i=0;i<n;++i) assert(!mmi_csm_feed(&parser,frame+i,1,delivered,a));
        assert(f.sends==1 && cp_auth_state(a)==CP_AUTH_WAIT_CHALLENGE);free(storage);
    }END();
#undef NEW
#undef END
    return count;
}
static unsigned der_tests(void)
{
    unsigned char good[]={0x30,6,2,1,1,2,1,2},bad[sizeof(good)],data[128];
    struct { unsigned char before[8],out[64],after[8]; } guard;
    unsigned i,j,count=0;uint32_t random=0x12345678;
    assert(!cp_ecdsa_der_to_raw(good,sizeof(good),guard.out) && guard.out[31]==1 && guard.out[63]==2);++count;
    memcpy(bad,good,sizeof(good));bad[4]=0;assert(cp_ecdsa_der_to_raw(bad,sizeof(bad),guard.out));++count;
    memcpy(bad,good,sizeof(good));bad[4]=0x80;assert(cp_ecdsa_der_to_raw(bad,sizeof(bad),guard.out));++count;
    memcpy(bad,good,sizeof(good));bad[1]=0x80;assert(cp_ecdsa_der_to_raw(bad,sizeof(bad),guard.out));++count;
    for (i=0;i<50000;++i) {
        size_t n=i%sizeof(data);const unsigned char *cert_data=NULL;size_t cert_length=0;
        for (j=0;j<n;++j) { random=random*1664525u+1013904223u;data[j]=(unsigned char)(random>>24); }
        memset(&guard,0xa5,sizeof(guard));cp_ecdsa_der_to_raw(data,n,guard.out);
        cp_p7b_single_certificate(data,n,&cert_data,&cert_length);
        for (j=0;j<8;++j) assert(guard.before[j]==0xa5 && guard.after[j]==0xa5);
    }
    return count+1;
}
int main(int argc,char **argv)
{
    if (argc==4 && !strcmp(argv[1],"identity")) {
        struct cp_soft_identity *identity;struct cp_identity_provider provider;
        unsigned char signature[64],digest[32],certificate[16384];size_t n=0,cert_length=0;char error[160];unsigned i;
        identity=cp_identity_open(argv[2],argv[3],error,sizeof(error));
        if (!identity) { printf("identity_load_failed=%s\n",error);return 3; }
        provider=cp_identity_provider(identity);memset(digest,0x42,sizeof(digest));
        assert(!provider.certificate(provider.context,certificate,sizeof(certificate),&cert_length) && cert_length>0);
        assert(!provider.sign_digest(provider.context,digest,32,signature,sizeof(signature),&n) && n==64);
        printf("synthetic_signature=");for (i=0;i<n;++i) printf("%02x",signature[i]);puts("");
        cp_identity_close(identity);return 0;
    }
    printf("PASS state_cases=%u der_cases=%u fuzz_inputs=50000 synthetic_peer_only=1\n",state_tests(),der_tests());
    return 0;
}
