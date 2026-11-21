/* SPDX-License-Identifier: GPL-3.0-only. Referenced DiPlay PairSetup/PairVerify/Srp6a.
 * The fixed 3939 code is the protocol's SRP setup value, not MFi authentication. */
#include "../include/cp_pairing.h"
#include "../vendor/monocypher/monocypher-ed25519.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
struct cp_pairing {
    enum cp_pairing_mode mode;struct cp_pairing_store store;unsigned step,complete,failed;
    unsigned char id[128],secret[64],public[32],own[32],peer[32],shared[64],encryption[32],read_key[32],write_key[32],salt[16],B[384];size_t id_length;
    uint64_t last,start;void *library,*context,*N,*g,*verifier,*private_exponent;
    int (*random)(unsigned char *,int),(*num_bits)(const void *),(*to_bytes)(const void *,unsigned char *),(*compare)(const void *,const void *);
    void *(*bn_new)(void),*(*from_bytes)(const unsigned char *,int,void *),*(*ctx_new)(void);
    void (*bn_free)(void *),(*ctx_free)(void *);
    int (*set_word)(void *,unsigned long),(*multiply)(void *,const void *,const void *,const void *,void *),(*add)(void *,const void *,const void *,const void *,void *);
    int (*power)(void *,const void *,const void *,const void *,void *,void *);
};
static void *library_open(const char *s)
{
#ifdef _WIN32
    return (void *)LoadLibraryA(s);
#else
    return dlopen(s,RTLD_NOW|RTLD_LOCAL);
#endif
}
static void library_close(void *p)
{
#ifdef _WIN32
    FreeLibrary((HMODULE)p);
#else
    dlclose(p);
#endif
}
static void *symbol(void *p,const char *s)
{
#ifdef _WIN32
    return (void *)GetProcAddress((HMODULE)p,s);
#else
    return dlsym(p,s);
#endif
}
int cp_tlv8_get(const unsigned char *s,size_t length,unsigned wanted,unsigned char *out,size_t capacity,size_t *written)
{
    unsigned seen[256]={0},last=256,last_size=0,count=0,type,n;size_t pos=0,total=0;
    if ((!s && length) || length>4096 || wanted>254 || !written) return -1;
    while (pos<length) {
        if (length-pos<2 || ++count>128) return -1;type=s[pos++];n=s[pos++];if (n>length-pos || (type==255 && n)) return -1;
        if (type!=255) {
            if (seen[type] && (last!=type || last_size!=255)) return -1;
            seen[type]=1;if (type==wanted) { if (n>capacity-total) return -1;total+=n; }
        }
        last=type;last_size=n;pos+=n;
    }
    if (!seen[wanted]) return 1;*written=total;if (!out) return total?-1:0;
    pos=total=0;
    while (pos<length) { type=s[pos++];n=s[pos++];if (type==wanted) { if (n) memcpy(out+total,s+pos,n);total+=n; }pos+=n; }return 0;
}
int cp_tlv8_append(unsigned char *out,size_t capacity,size_t *used,unsigned type,const unsigned char *data,size_t length)
{
    size_t size,n,offset=0;
    if (!out || !used || *used>capacity || type>254 || (!data && length) || length>4096) return -1;
    size=length+2*(length?((length+254)/255):1);if (size>capacity-*used) return -1;
    do { n=length-offset;if (n>255) n=255;out[(*used)++]=(unsigned char)type;out[(*used)++]=(unsigned char)n;if (n) memcpy(out+*used,data+offset,n);*used+=n;offset+=n; } while (offset<length);return 0;
}
static int get(const unsigned char *data,size_t length,unsigned type,unsigned char *out,size_t expected)
{ size_t n=0;return cp_tlv8_get(data,length,type,out,expected,&n) || n!=expected?-1:0; }
static int append(unsigned char *out,size_t capacity,size_t *used,unsigned type,const unsigned char *data,size_t length)
{ return cp_tlv8_append(out,capacity,used,type,data,length); }
static void hkdf(unsigned char key[32],const unsigned char *shared,size_t length,const char *salt,const char *info)
{ crypto_sha512_hkdf(key,32,shared,length,(const unsigned char *)salt,strlen(salt),(const unsigned char *)info,strlen(info)); }
static int seal(const unsigned char key[32],const char *label,const unsigned char *input,size_t length,unsigned char *out)
{ crypto_aead_ctx c;unsigned char nonce[12]={0};memcpy(nonce+4,label,8);crypto_aead_init_ietf(&c,key,nonce);crypto_aead_write(&c,out,out+length,NULL,0,input,length);crypto_wipe(&c,sizeof(c));return 0; }
static int open_sealed(const unsigned char key[32],const char *label,const unsigned char *input,size_t length,unsigned char *out)
{ crypto_aead_ctx c;unsigned char nonce[12]={0};int rc;if (length<16) return -1;memcpy(nonce+4,label,8);crypto_aead_init_ietf(&c,key,nonce);rc=crypto_aead_read(&c,out,input+length-16,NULL,0,input,length-16);crypto_wipe(&c,sizeof(c));return rc; }
static int padded(struct cp_pairing *p,void *bn,unsigned char out[384])
{ int n=p->num_bits(bn);size_t bytes;if (n<1 || n>3072) return -1;bytes=((unsigned)n+7)/8;memset(out,0,384);return p->to_bytes(bn,out+384-bytes)==(int)bytes?0:-1; }
static void hash(crypto_sha512_ctx *h,const void *data,size_t n) { crypto_sha512_update(h,data,n); }
static int srp_start(struct cp_pairing *p)
{
    static const char prime[]=
        "FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD129024E088A67CC74"
        "020BBEA63B139B22514A08798E3404DDEF9519B3CD3A431B302B0A6DF25F1437"
        "4FE1356D6D51C245E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7ED"
        "EE386BFB5A899FA5AE9F24117C4B1FE649286651ECE45B3DC2007CB8A163BF05"
        "98DA48361C55D39A69163FA8FD24CF5F83655D23DCA3AD961C62F356208552BB"
        "9ED529077096966D670C354E4ABC9804F1746C08CA18217C32905E462E36CE3B"
        "E39E772C180E86039B2783A2EC07A28FB5C55DF06F4C52C9DE2BCBF6955817183"
        "995497CEA956AE515D2261898FA051015728E5A8AAAC42DAD33170D04507A33A"
        "85521ABDF1CBA64ECFB850458DBEF0A8AEA71575D060C7DB3970F85A6E1E4C7AB"
        "F5AE8CDB0933D71E8C94E04A25619DCEE3D2261AD2EE6BF12FFA06D98A0864D8"
        "7602733EC86A64521F2B18177B200CBBE117577A615D6C770988C0BAD946E208"
        "E24FA074E5AB3143DB5BFCE0FD108E4B82D120A93AD2CAFFFFFFFFFFFFFFFF";
    unsigned char N[384],G[384],digest[64],credential[64],exponent[32];size_t i;void *k=NULL,*x=NULL,*temporary=NULL,*B=NULL;int rc=-1;crypto_sha512_ctx h;
    if (strlen(prime)!=768) return -1;
    for (i=0;i<384;++i) { unsigned a=prime[2*i],b=prime[2*i+1];a=a>='A'?a-'A'+10:a-'0';b=b>='A'?b-'A'+10:b-'0';N[i]=(unsigned char)((a<<4)|b); }
    p->N=p->from_bytes(N,384,NULL);p->g=p->bn_new();p->verifier=p->bn_new();p->context=p->ctx_new();temporary=p->bn_new();B=p->bn_new();
    if (!p->N || !p->g || !p->verifier || !p->context || !temporary || !B || p->set_word(p->g,5)!=1 || p->random(p->salt,16)!=1 || p->random(exponent,32)!=1) goto done;
    p->private_exponent=p->from_bytes(exponent,32,NULL);if (!p->private_exponent || !p->num_bits(p->private_exponent) || padded(p,p->g,G)) goto done;
    crypto_sha512_init(&h);hash(&h,N,384);hash(&h,G,384);crypto_sha512_final(&h,digest);k=p->from_bytes(digest,64,NULL);
    crypto_sha512(credential,(const unsigned char *)"Pair-Setup:3939",15);crypto_sha512_init(&h);hash(&h,p->salt,16);hash(&h,credential,64);crypto_sha512_final(&h,digest);x=p->from_bytes(digest,64,NULL);
    if (!k || !x || p->power(p->verifier,p->g,x,p->N,p->context,NULL)!=1 || p->power(temporary,p->g,p->private_exponent,p->N,p->context,NULL)!=1 || p->multiply(B,k,p->verifier,p->N,p->context)!=1 || p->add(B,B,temporary,p->N,p->context)!=1 || padded(p,B,p->B)) goto done;
    rc=0;
done:
    if (k) p->bn_free(k);if (x) p->bn_free(x);if (temporary) p->bn_free(temporary);if (B) p->bn_free(B);crypto_wipe(exponent,32);crypto_wipe(digest,64);crypto_wipe(credential,64);return rc;
}
static int srp_verify(struct cp_pairing *p,const unsigned char A[384],const unsigned char proof[64],unsigned char server_proof[64])
{
    void *a=NULL,*u=NULL,*S=NULL,*v=NULL;unsigned char digest[64],secret[384],N[384],hashN[64],hashG[64],expected[64];crypto_sha512_ctx h;int rc=-1,n;unsigned i;
    a=p->from_bytes(A,384,NULL);S=p->bn_new();v=p->bn_new();if (!a || !S || !v || !p->num_bits(a) || p->compare(a,p->N)>=0) goto done;
    crypto_sha512_init(&h);hash(&h,A,384);hash(&h,p->B,384);crypto_sha512_final(&h,digest);u=p->from_bytes(digest,64,NULL);if (!u || !p->num_bits(u)) goto done;
    if (p->power(v,p->verifier,u,p->N,p->context,NULL)!=1 || p->multiply(S,a,v,p->N,p->context)!=1 || p->power(S,S,p->private_exponent,p->N,p->context,NULL)!=1) goto done;
    n=p->to_bytes(S,secret);if (n<1 || n>384) goto done;crypto_sha512(p->shared,secret,(size_t)n);
    if (padded(p,p->N,N)) goto done;crypto_sha512(hashN,N,384);secret[0]=5;crypto_sha512(hashG,secret,1);
    for (i=0;i<64;++i) hashN[i]^=hashG[i];crypto_sha512(hashG,(const unsigned char *)"Pair-Setup",10);
    crypto_sha512_init(&h);hash(&h,hashN,64);hash(&h,hashG,64);hash(&h,p->salt,16);hash(&h,A,384);hash(&h,p->B,384);hash(&h,p->shared,64);crypto_sha512_final(&h,expected);
    if (crypto_verify64(expected,proof)) goto done;
    crypto_sha512_init(&h);hash(&h,A,384);hash(&h,proof,64);hash(&h,p->shared,64);crypto_sha512_final(&h,server_proof);rc=0;
done:
    if (a) p->bn_free(a);if (u) p->bn_free(u);if (S) p->bn_free(S);if (v) p->bn_free(v);crypto_wipe(secret,sizeof(secret));crypto_wipe(expected,64);crypto_wipe(digest,64);return rc;
}
struct cp_pairing *cp_pairing_create(enum cp_pairing_mode mode,const unsigned char seed[32],const unsigned char *id,size_t id_length,const struct cp_pairing_store *store,const char *crypto,uint64_t now)
{
    struct cp_pairing *p;unsigned char copy[32];size_t i;
    static const char *names[]={"/usr/lib/libcrypto.so.1.0.0","/usr/lib/libcrypto.so.0.9.8","/usr/lib/libcrypto.so","/lib/libcrypto.so"};
    if ((mode!=CP_PAIR_SETUP && mode!=CP_PAIR_VERIFY) || !seed || !id || !id_length || id_length>128 || !store || !store->lookup || !store->save) return NULL;
    p=calloc(1,sizeof(*p));if (!p) return NULL;p->mode=mode;p->store=*store;p->start=p->last=now;p->id_length=id_length;memcpy(p->id,id,id_length);memcpy(copy,seed,32);crypto_ed25519_key_pair(p->secret,p->public,copy);
    if (crypto) p->library=library_open(crypto);else for (i=0;i<sizeof(names)/sizeof(names[0]) && !p->library;++i) p->library=library_open(names[i]);if (!p->library) goto failed;
#define LOAD(member,type,name) p->member=(type)symbol(p->library,name);if (!p->member) goto failed
    LOAD(random,int (*)(unsigned char *,int),"RAND_bytes");
    if (mode==CP_PAIR_SETUP) {
        LOAD(bn_new,void *(*)(void),"BN_new");LOAD(bn_free,void (*)(void *),"BN_clear_free");LOAD(ctx_new,void *(*)(void),"BN_CTX_new");LOAD(ctx_free,void (*)(void *),"BN_CTX_free");
        LOAD(from_bytes,void *(*)(const unsigned char *,int,void *),"BN_bin2bn");LOAD(to_bytes,int (*)(const void *,unsigned char *),"BN_bn2bin");LOAD(num_bits,int (*)(const void *),"BN_num_bits");LOAD(compare,int (*)(const void *,const void *),"BN_cmp");
        LOAD(set_word,int (*)(void *,unsigned long),"BN_set_word");LOAD(multiply,int (*)(void *,const void *,const void *,const void *,void *),"BN_mod_mul");LOAD(add,int (*)(void *,const void *,const void *,const void *,void *),"BN_mod_add");
        LOAD(power,int (*)(void *,const void *,const void *,const void *,void *,void *),"BN_mod_exp_mont_consttime");
    }
#undef LOAD
    return p;
failed:cp_pairing_destroy(p);return NULL;
}
void cp_pairing_destroy(struct cp_pairing *p)
{
    if (!p) return;
    if (p->N) p->bn_free(p->N);if (p->g) p->bn_free(p->g);if (p->verifier) p->bn_free(p->verifier);if (p->private_exponent) p->bn_free(p->private_exponent);if (p->context) p->ctx_free(p->context);
    if (p->library) library_close(p->library);crypto_wipe(p,sizeof(*p));free(p);
}
int cp_pairing_complete(const struct cp_pairing *p) { return p && p->complete && !p->failed; }
int cp_pairing_keys(const struct cp_pairing *p,unsigned char read_key[32],unsigned char write_key[32])
{ if (!p || p->mode!=CP_PAIR_VERIFY || !cp_pairing_complete(p) || !read_key || !write_key) return -1;memcpy(read_key,p->read_key,32);memcpy(write_key,p->write_key,32);return 0; }
int cp_pairing_event_keys(const struct cp_pairing *p,unsigned char read_key[32],unsigned char write_key[32])
{
 if(!p||p->mode!=CP_PAIR_VERIFY||!cp_pairing_complete(p)||!read_key||!write_key)return -1;
 hkdf(read_key,p->shared,32,"Events-Salt","Events-Read-Encryption-Key");
 hkdf(write_key,p->shared,32,"Events-Salt","Events-Write-Encryption-Key");return 0;
}
int cp_pairing_stream_key(const struct cp_pairing *p,uint64_t id,int from_phone,unsigned char key[32])
{
    char salt[64],digits[21];unsigned n=0,i;size_t used=15;
    if (!p || p->mode!=CP_PAIR_VERIFY || !cp_pairing_complete(p) || !key || (from_phone!=0 && from_phone!=1)) return -1;
    do { digits[n++]=(char)('0'+id%10);id/=10; } while (id);
    memcpy(salt,"DataStream-Salt",15);for (i=0;i<n;++i) salt[used++]=digits[n-1-i];salt[used]=0;
    hkdf(key,p->shared,32,salt,from_phone?"DataStream-Output-Encryption-Key":"DataStream-Input-Encryption-Key");return 0;
}
int cp_pairing_handle(struct cp_pairing *p,const unsigned char *input,size_t length,unsigned char *out,size_t capacity,size_t *written,uint64_t now)
{
    unsigned char state,next,buffer[1024],sealed[1024],sub[512],sign_data[384],signature[64],key[32],identifier[128],controller[32],A[384],proof[64],private_key[32];
    size_t n=0,used=0,sub_length=0,id_length=0;unsigned i,nonzero=0;int rc=-1;
    if (!p || !input || !out || !written || capacity<1024 || length>4096 || p->failed || p->complete) return -1;
    if (now<p->last || now<p->start || now-p->start>=30000) goto failed;p->last=now;
    if (get(input,length,6,&state,1)) goto failed;
    if (p->mode==CP_PAIR_VERIFY) {
        if (!p->step && state==1) {
            if (get(input,length,3,p->peer,32) || p->random(private_key,32)!=1) goto failed;
            crypto_x25519_public_key(p->own,private_key);crypto_x25519(p->shared,private_key,p->peer);crypto_wipe(private_key,32);
            for (i=0;i<32;++i) nonzero|=p->shared[i];if (!nonzero) goto failed;
            hkdf(p->encryption,p->shared,32,"Pair-Verify-Encrypt-Salt","Pair-Verify-Encrypt-Info");
            memcpy(sign_data,p->own,32);memcpy(sign_data+32,p->id,p->id_length);memcpy(sign_data+32+p->id_length,p->peer,32);
            crypto_ed25519_sign(signature,p->secret,sign_data,64+p->id_length);
            if (append(sub,sizeof(sub),&sub_length,1,p->id,p->id_length) || append(sub,sizeof(sub),&sub_length,10,signature,64)) goto failed;
            seal(p->encryption,"PV-Msg02",sub,sub_length,sealed);next=2;
            if (append(buffer,sizeof(buffer),&used,6,&next,1) || append(buffer,sizeof(buffer),&used,3,p->own,32) || append(buffer,sizeof(buffer),&used,5,sealed,sub_length+16)) goto failed;p->step=2;
        } else if (p->step==2 && state==3) {
            if (cp_tlv8_get(input,length,5,sealed,sizeof(sealed),&n) || n<16 || n>sizeof(sub)+16 || open_sealed(p->encryption,"PV-Msg03",sealed,n,sub)) goto failed;
            if (cp_tlv8_get(sub,n-16,1,identifier,sizeof(identifier),&id_length) || !id_length || get(sub,n-16,10,signature,64) || p->store.lookup(p->store.context,identifier,id_length,controller)) goto failed;
            memcpy(sign_data,p->peer,32);memcpy(sign_data+32,identifier,id_length);memcpy(sign_data+32+id_length,p->own,32);
            if (crypto_ed25519_check(signature,controller,sign_data,64+id_length)) goto failed;
            hkdf(p->read_key,p->shared,32,"Control-Salt","Control-Write-Encryption-Key");hkdf(p->write_key,p->shared,32,"Control-Salt","Control-Read-Encryption-Key");next=4;
            if (append(buffer,sizeof(buffer),&used,6,&next,1)) goto failed;p->complete=1;
        } else goto failed;
    } else {
        if (!p->step && state==1) {
            if (srp_start(p)) goto failed;next=2;
            if (append(buffer,sizeof(buffer),&used,6,&next,1) || append(buffer,sizeof(buffer),&used,3,p->B,384) || append(buffer,sizeof(buffer),&used,2,p->salt,16)) goto failed;p->step=2;
        } else if (p->step==2 && state==3) {
            if (get(input,length,3,A,384) || get(input,length,4,proof,64) || srp_verify(p,A,proof,signature)) goto failed;next=4;
            if (append(buffer,sizeof(buffer),&used,6,&next,1) || append(buffer,sizeof(buffer),&used,4,signature,64)) goto failed;p->step=4;
        } else if (p->step==4 && state==5) {
            hkdf(p->encryption,p->shared,64,"Pair-Setup-Encrypt-Salt","Pair-Setup-Encrypt-Info");
            if (cp_tlv8_get(input,length,5,sealed,sizeof(sealed),&n) || n<16 || n>sizeof(sub)+16 || open_sealed(p->encryption,"PS-Msg05",sealed,n,sub)) goto failed;
            if (cp_tlv8_get(sub,n-16,1,identifier,sizeof(identifier),&id_length) || !id_length || get(sub,n-16,3,controller,32) || get(sub,n-16,10,signature,64)) goto failed;
            hkdf(key,p->shared,64,"Pair-Setup-Controller-Sign-Salt","Pair-Setup-Controller-Sign-Info");memcpy(sign_data,key,32);memcpy(sign_data+32,identifier,id_length);memcpy(sign_data+32+id_length,controller,32);
            if (crypto_ed25519_check(signature,controller,sign_data,64+id_length)) goto failed;
            hkdf(key,p->shared,64,"Pair-Setup-Accessory-Sign-Salt","Pair-Setup-Accessory-Sign-Info");memcpy(sign_data,key,32);memcpy(sign_data+32,p->id,p->id_length);memcpy(sign_data+32+p->id_length,p->public,32);crypto_ed25519_sign(signature,p->secret,sign_data,64+p->id_length);
            sub_length=0;if (append(sub,sizeof(sub),&sub_length,1,p->id,p->id_length) || append(sub,sizeof(sub),&sub_length,3,p->public,32) || append(sub,sizeof(sub),&sub_length,10,signature,64)) goto failed;
            seal(p->encryption,"PS-Msg06",sub,sub_length,sealed);next=6;
            if (append(buffer,sizeof(buffer),&used,6,&next,1) || append(buffer,sizeof(buffer),&used,5,sealed,sub_length+16)) goto failed;
            if (p->store.save(p->store.context,identifier,id_length,controller)) goto failed;p->complete=1;
        } else goto failed;
    }
    memcpy(out,buffer,used);*written=used;rc=0;goto done;
failed:p->failed=1;crypto_wipe(p->shared,64);crypto_wipe(p->encryption,32);crypto_wipe(p->read_key,32);crypto_wipe(p->write_key,32);
done:
    crypto_wipe(private_key,sizeof(private_key));crypto_wipe(key,sizeof(key));crypto_wipe(proof,sizeof(proof));crypto_wipe(signature,sizeof(signature));crypto_wipe(sub,sizeof(sub));crypto_wipe(sign_data,sizeof(sign_data));return rc;
}
