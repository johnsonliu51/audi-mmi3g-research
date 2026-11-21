/* SPDX-License-Identifier: GPL-3.0-only. P-256 provider via opaque OpenSSL APIs.
 * No OpenSSL structure layout or version-specific NID number is assumed.
 * Credentials are provisioned separately; synthetic test credentials are never trusted by a phone.
 */
#define _POSIX_C_SOURCE 200112L
#include "../include/cp_identity.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#endif

struct cp_soft_identity {
    void *library,*pkey,*ec;
    void *(*pkcs8)(void **,const unsigned char **,long);
    void *(*key_from_pkcs8)(const void *);
    void (*pkcs8_free)(void *);
    void (*key_free)(void *);
    void *(*ec_from_key)(void *);
    void (*ec_free)(void *);
    const void *(*group)(const void *);
    int (*curve)(const void *);
    int (*nid)(const char *);
    void *(*x509)(void **,const unsigned char **,long);
    void *(*public_key)(void *);
    void (*x509_free)(void *);
    int (*sign)(int,const unsigned char *,int,unsigned char *,unsigned int *,void *);
    int (*verify)(int,const unsigned char *,int,const unsigned char *,int,void *);
    int (*random)(unsigned char *,int);
    unsigned char certificate[16384];size_t certificate_length;
};
static void erase(void *data,size_t length)
{ volatile unsigned char *p=data;while (length--) *p++=0; }
static void *library_open(const char *name)
{
#ifdef _WIN32
    return (void *)LoadLibraryA(name);
#else
    return dlopen(name,RTLD_NOW|RTLD_LOCAL);
#endif
}
static void library_close(void *handle)
{
    if (!handle) return;
#ifdef _WIN32
    FreeLibrary((HMODULE)handle);
#else
    dlclose(handle);
#endif
}
static void *symbol(void *handle,const char *name)
{
#ifdef _WIN32
    return (void *)GetProcAddress((HMODULE)handle,name);
#else
    return dlsym(handle,name);
#endif
}
static void error_text(char *out,size_t capacity,const char *text)
{ if (out && capacity) { size_t n=strlen(text);if (n>=capacity) n=capacity-1;memcpy(out,text,n);out[n]=0; } }
static int read_file(const char *directory,const char *name,unsigned char *out,size_t capacity,size_t *length,int private_file)
{
    char path[1024];FILE *file;size_t n;int extra;
    if (strlen(directory)+strlen(name)+2>sizeof(path)) return -1;
    strcpy(path,directory);strcat(path,"/");strcat(path,name);
#ifdef _WIN32
    {
        DWORD attributes=GetFileAttributesA(path);
        (void)private_file;
        if (attributes==INVALID_FILE_ATTRIBUTES || (attributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))) return -1;
    }
#else
    {
        struct stat status;
        if (lstat(path,&status) || !S_ISREG(status.st_mode) || status.st_size<1 ||
            status.st_size>(off_t)capacity) return -1;
        if (private_file && (status.st_uid!=geteuid() || (status.st_mode&077))) return -1;
    }
#endif
    file=fopen(path,"rb");if (!file) return -1;
    n=fread(out,1,capacity,file);extra=fgetc(file);
    if (ferror(file) || extra!=EOF || !n) { fclose(file);return -1; }
    fclose(file);*length=n;return 0;
}
void cp_identity_close(struct cp_soft_identity *p)
{
    if (!p) return;
    if (p->ec && p->ec_free) p->ec_free(p->ec);
    if (p->pkey && p->key_free) p->key_free(p->pkey);
    library_close(p->library);erase(p,sizeof(*p));free(p);
}
struct cp_soft_identity *cp_identity_open(const char *directory,const char *crypto_library,char *error,size_t capacity)
{
    struct cp_soft_identity *p=NULL;
    unsigned char *key=NULL,digest[32],signature[80];
    const unsigned char *cursor,*certificate;
    size_t key_length=0,certificate_length=0;
    unsigned int signature_length=0;
    void *pkcs8=NULL,*cert=NULL,*pubkey=NULL,*public_ec=NULL;
    int curve;
    unsigned i;
    const char *reason="invalid identity arguments";
    static const char *const defaults[]={"/usr/lib/libcrypto.so","/usr/lib/libcrypto.so.2","/usr/lib/libcrypto.so.0.9.8","/lib/libcrypto.so"};
    if (!directory) goto done;
    p=calloc(1,sizeof(*p));key=malloc(16384);if (!p || !key) { reason="identity allocation failed";goto done; }
    if (crypto_library) p->library=library_open(crypto_library);
    else for (i=0;i<sizeof(defaults)/sizeof(defaults[0]);++i) { p->library=library_open(defaults[i]);if (p->library) break; }
    if (!p->library) { reason="crypto backend unavailable";goto done; }
#define LOAD(member,type,name) p->member=(type)symbol(p->library,name);if (!p->member) { reason="required crypto API unavailable";goto done; }
    LOAD(pkcs8,void *(*)(void **,const unsigned char **,long),"d2i_PKCS8_PRIV_KEY_INFO")
    LOAD(key_from_pkcs8,void *(*)(const void *),"EVP_PKCS82PKEY")
    LOAD(pkcs8_free,void (*)(void *),"PKCS8_PRIV_KEY_INFO_free")
    LOAD(key_free,void (*)(void *),"EVP_PKEY_free")
    LOAD(ec_from_key,void *(*)(void *),"EVP_PKEY_get1_EC_KEY")
    LOAD(ec_free,void (*)(void *),"EC_KEY_free")
    LOAD(group,const void *(*)(const void *),"EC_KEY_get0_group")
    LOAD(curve,int (*)(const void *),"EC_GROUP_get_curve_name")
    LOAD(nid,int (*)(const char *),"OBJ_txt2nid")
    LOAD(x509,void *(*)(void **,const unsigned char **,long),"d2i_X509")
    LOAD(public_key,void *(*)(void *),"X509_get_pubkey")
    LOAD(x509_free,void (*)(void *),"X509_free")
    LOAD(sign,int (*)(int,const unsigned char *,int,unsigned char *,unsigned int *,void *),"ECDSA_sign")
    LOAD(verify,int (*)(int,const unsigned char *,int,const unsigned char *,int,void *),"ECDSA_verify")
    LOAD(random,int (*)(unsigned char *,int),"RAND_bytes")
#undef LOAD
    reason="identity files unavailable or invalid permissions";
    if (read_file(directory,"identity.pk8",key,16384,&key_length,1) ||
        read_file(directory,"certificate.p7b",p->certificate,sizeof(p->certificate),&p->certificate_length,0)) goto done;
    reason="identity encoding invalid";cursor=key;
    pkcs8=p->pkcs8(NULL,&cursor,(long)key_length);
    if (!pkcs8 || cursor!=key+key_length) goto done;
    p->pkey=p->key_from_pkcs8(pkcs8);p->pkcs8_free(pkcs8);pkcs8=NULL;
    erase(key,16384);
    if (!p->pkey || !(p->ec=p->ec_from_key(p->pkey))) goto done;
    curve=p->nid("prime256v1");
    reason="identity curve must be named P-256";
    if (curve<=0 || !p->group(p->ec) || p->curve(p->group(p->ec))!=curve) goto done;
    reason="expected one DER X.509 certificate in PKCS7 SignedData";
    if (cp_p7b_single_certificate(p->certificate,p->certificate_length,&certificate,&certificate_length)) goto done;
    cursor=certificate;cert=p->x509(NULL,&cursor,(long)certificate_length);
    if (!cert || cursor!=certificate+certificate_length) goto done;
    pubkey=p->public_key(cert);
    if (!pubkey || !(public_ec=p->ec_from_key(pubkey)) || !p->group(public_ec) || p->curve(p->group(public_ec))!=curve) goto done;
    reason="identity key and certificate do not match or crypto failed";
    if (p->random(digest,sizeof(digest))!=1 ||
        p->sign(0,digest,sizeof(digest),signature,&signature_length,p->ec)!=1 || signature_length>sizeof(signature) ||
        p->verify(0,digest,sizeof(digest),signature,(int)signature_length,public_ec)!=1) goto done;
    if (public_ec) p->ec_free(public_ec);
    if (pubkey) p->key_free(pubkey);
    if (cert) p->x509_free(cert);
    erase(digest,sizeof(digest));erase(signature,sizeof(signature));free(key);
    error_text(error,capacity,"local identity consistent; phone acceptance unverified");return p;
done:
    if (key) { erase(key,16384);free(key); }
    if (p && pkcs8 && p->pkcs8_free) p->pkcs8_free(pkcs8);
    if (p && public_ec && p->ec_free) p->ec_free(public_ec);
    if (p && pubkey && p->key_free) p->key_free(pubkey);
    if (p && cert && p->x509_free) p->x509_free(cert);
    erase(digest,sizeof(digest));erase(signature,sizeof(signature));
    cp_identity_close(p);error_text(error,capacity,reason);return NULL;
}
static int certificate_copy(void *context,unsigned char *out,size_t capacity,size_t *length)
{
    struct cp_soft_identity *p=context;
    if (!p || !out || !length || capacity<p->certificate_length) return -1;
    memcpy(out,p->certificate,p->certificate_length);*length=p->certificate_length;return 0;
}
static int sign_digest(void *context,const unsigned char *digest,size_t length,unsigned char *out,size_t capacity,size_t *written)
{
    struct cp_soft_identity *p=context;unsigned char signature[80];unsigned int n=0;int rc;
    if (!p || !digest || length!=32 || !out || capacity<64 || !written) return -1;
    rc=p->sign(0,digest,32,signature,&n,p->ec);
    if (rc!=1 || n>sizeof(signature)) { erase(signature,sizeof(signature));return -1; }
    rc=cp_ecdsa_der_to_raw(signature,n,out);erase(signature,sizeof(signature));
    if (rc) return -1;*written=64;return 0;
}
struct cp_identity_provider cp_identity_provider(struct cp_soft_identity *p)
{
    struct cp_identity_provider provider;
    provider.context=p;provider.certificate=certificate_copy;provider.sign_digest=sign_digest;return provider;
}
