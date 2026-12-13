/* SPDX-License-Identifier: GPL-3.0-only. DiPlay MfiSapAuthSetup v3 port. */
#include "../include/cp_sap.h"
#include "../vendor/monocypher/monocypher.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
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
static void be32(unsigned char *s,size_t n) { s[0]=(unsigned char)(n>>24);s[1]=(unsigned char)(n>>16);s[2]=(unsigned char)(n>>8);s[3]=(unsigned char)n; }
int cp_sap_respond(const struct cp_identity_provider *identity,const char *library,const unsigned char *request,size_t request_length,unsigned char *response,size_t capacity,size_t *written)
{
    void *lib=NULL,*context=NULL;unsigned char private_key[32],public_key[32],shared[32],material[64],digest[32],key[20],iv[20],signature[64],encrypted[80],*certificate=NULL;
    size_t certificate_length=0,signature_length=0,i;unsigned nonzero=0;int n=0,tail=0,rc=-1;
    int (*random)(unsigned char *,int);unsigned char *(*sha1)(const unsigned char *,size_t,unsigned char *),*(*sha256)(const unsigned char *,size_t,unsigned char *);
    void *(*create)(void);void (*destroy)(void *);const void *(*aes)(void);
    int (*init)(void *,const void *,void *,const unsigned char *,const unsigned char *,int),(*update)(void *,unsigned char *,int *,const unsigned char *,int),(*final)(void *,unsigned char *,int *);
    static const char *names[]={"/usr/lib/libcrypto.so.1.0.0","/usr/lib/libcrypto.so.0.9.8","/usr/lib/libcrypto.so","/lib/libcrypto.so"};
    if (!identity || !identity->certificate || !identity->sign_digest || !request || request_length!=33 || request[0]!=1 || !response || !written) return -1;
    if (library) lib=library_open(library);else for (i=0;i<sizeof(names)/sizeof(names[0]) && !lib;++i) lib=library_open(names[i]);if (!lib) return -1;
#define LOAD(variable,type,name) variable=(type)symbol(lib,name);if (!variable) goto done
    LOAD(random,int (*)(unsigned char *,int),"RAND_bytes");
    LOAD(sha1,unsigned char *(*)(const unsigned char *,size_t,unsigned char *),"SHA1");LOAD(sha256,unsigned char *(*)(const unsigned char *,size_t,unsigned char *),"SHA256");
    LOAD(aes,const void *(*)(void),"EVP_aes_128_ctr");
    create=(void *(*)(void))symbol(lib,"EVP_CIPHER_CTX_new");if (!create) create=(void *(*)(void))symbol(lib,"EVP_CIPHER_CTX_create");
    destroy=(void (*)(void *))symbol(lib,"EVP_CIPHER_CTX_free");if (!destroy) destroy=(void (*)(void *))symbol(lib,"EVP_CIPHER_CTX_destroy");if (!create || !destroy) goto done;
    LOAD(init,int (*)(void *,const void *,void *,const unsigned char *,const unsigned char *,int),"EVP_CipherInit_ex");
    LOAD(update,int (*)(void *,unsigned char *,int *,const unsigned char *,int),"EVP_CipherUpdate");LOAD(final,int (*)(void *,unsigned char *,int *),"EVP_CipherFinal_ex");
#undef LOAD
    certificate=malloc(16384);if (!certificate) goto done;
    if (identity->certificate(identity->context,certificate,16384,&certificate_length) || !certificate_length || certificate_length>16384 || capacity<40+certificate_length+64) goto done;
    if (random(private_key,32)!=1) goto done;
    crypto_x25519_public_key(public_key,private_key);crypto_x25519(shared,private_key,request+1);
    for (i=0;i<32;++i) nonzero|=shared[i];if (!nonzero) goto done;
    memcpy(material,"AES-KEY",7);memcpy(material+7,shared,32);if (!sha1(material,39,key)) goto done;
    memcpy(material,"AES-IV",6);memcpy(material+6,shared,32);if (!sha1(material,38,iv)) goto done;
    memcpy(material,public_key,32);memcpy(material+32,request+1,32);if (!sha256(material,64,digest)) goto done;
    if (identity->sign_digest(identity->context,digest,32,signature,64,&signature_length) || signature_length!=64) goto done;
    context=create();if (!context || init(context,aes(),NULL,key,iv,1)!=1 || update(context,encrypted,&n,signature,64)!=1 || n!=64 || final(context,encrypted+n,&tail)!=1 || tail) goto done;
    memcpy(response,public_key,32);be32(response+32,certificate_length);memcpy(response+36,certificate,certificate_length);
    be32(response+36+certificate_length,64);memcpy(response+40+certificate_length,encrypted,64);*written=104+certificate_length;rc=0;
done:
    if (context) destroy(context);
    if (certificate) { crypto_wipe(certificate,16384);free(certificate); }
    crypto_wipe(private_key,sizeof(private_key));crypto_wipe(shared,sizeof(shared));crypto_wipe(material,sizeof(material));crypto_wipe(digest,sizeof(digest));crypto_wipe(key,sizeof(key));crypto_wipe(iv,sizeof(iv));crypto_wipe(signature,sizeof(signature));crypto_wipe(encrypted,sizeof(encrypted));
    library_close(lib);return rc;
}
