/* SPDX-License-Identifier: GPL-3.0-only. Bounded memory-BIO TLS over USBMUX. */
#include "../include/cp_tls.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
struct cp_tls {
    mmi_ld_stream lower;void *ssl_library,*crypto_library,*context,*ssl,*input,*output;
    int failed;uint64_t last;
    unsigned char pending[4096];size_t pending_pos,pending_size;
    const void *(*method)(void);
    void *(*context_new)(const void *);
    void (*context_free)(void *);
    long (*context_ctrl)(void *,int,long,void *);
    void (*context_verify)(void *,int,void *);
    int (*use_key)(void *,void *),(*use_certificate)(void *,void *),(*check_key)(const void *);
    void *(*ssl_new)(void *);
    void (*ssl_free)(void *),(*set_bio)(void *,void *,void *);
    int (*connect)(void *),(*get_error)(const void *,int),(*read)(void *,void *,int),(*write)(void *,const void *,int);
    const void *(*memory_method)(void);
    void *(*bio_new)(const void *),*(*bio_mem)(const void *,int);
    int (*bio_free)(void *),(*bio_read)(void *,void *,int),(*bio_write)(void *,const void *,int);
    long (*bio_ctrl)(void *,int,long,void *);
    void *(*pem_key)(void *,void **,void *,void *),*(*pem_certificate)(void *,void **,void *,void *);
    void (*key_free)(void *),(*certificate_free)(void *);
};
static void message(char *s,size_t n,const char *v)
{ size_t k=strlen(v);if (!s || !n) return;if (k>=n) k=n-1;memcpy(s,v,k);s[k]=0; }
static void *library_open(const char *s)
{
#ifdef _WIN32
    return (void *)LoadLibraryA(s);
#else
    return dlopen(s,RTLD_NOW|RTLD_LOCAL);
#endif
}
static void library_close(void *p)
{ if (!p) return;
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
static int no_password(char *buffer,int size,int writing,void *context)
{ (void)buffer;(void)size;(void)writing;(void)context;return 0; }
static void dispose(void *context)
{
    struct cp_tls *t=context;if (!t) return;
    if (t->ssl) t->ssl_free(t->ssl);
    else { if (t->input) t->bio_free(t->input);if (t->output) t->bio_free(t->output); }
    if (t->context) t->context_free(t->context);
    if (t->lower.close) t->lower.close(t->lower.context);
    library_close(t->ssl_library);library_close(t->crypto_library);memset(t,0,sizeof(*t));free(t);
}
static uint32_t remaining(struct cp_tls *t,uint64_t start,uint32_t timeout)
{
    uint64_t now=t->lower.now_ms(t->lower.context);
    if (now<t->last || now<start || now-start>=timeout) return 0;t->last=now;return timeout-(uint32_t)(now-start);
}
static int drain(struct cp_tls *t,uint64_t start,uint32_t timeout)
{
    int n;uint32_t left;ptrdiff_t sent;
    while (t->pending_pos<t->pending_size || t->bio_ctrl(t->output,10,0,NULL)>0) {
        if (t->pending_pos==t->pending_size) {
            n=t->bio_read(t->output,t->pending,sizeof(t->pending));if (n<=0) return -1;
            t->pending_pos=0;t->pending_size=(size_t)n;
        }
        while (t->pending_pos<t->pending_size) {
            left=remaining(t,start,timeout);if (!left) return -2;
            sent=t->lower.write(t->lower.context,t->pending+t->pending_pos,t->pending_size-t->pending_pos,left);
            if (sent<=0 || (size_t)sent>t->pending_size-t->pending_pos) return sent==-2?-2:-1;t->pending_pos+=(size_t)sent;
        }
    }return 0;
}
static int pump(struct cp_tls *t,int ssl_error,uint64_t start,uint32_t timeout)
{
    unsigned char buffer[4096];ptrdiff_t n;uint32_t left;int rc=drain(t,start,timeout);if (rc) return rc;
    if (ssl_error==3) return 0;
    if (ssl_error!=2) return -1;
    left=remaining(t,start,timeout);if (!left) return -2;
    n=t->lower.read(t->lower.context,buffer,sizeof(buffer),left);
    if (n<=0 || n>(ptrdiff_t)sizeof(buffer)) return n==-2?-2:-1;
    return t->bio_write(t->input,buffer,(int)n)==n?0:-1;
}
static ptrdiff_t transfer(struct cp_tls *t,void *data,size_t length,uint32_t timeout,int writing)
{
    int result,error,rc;uint64_t start;
    if (!t || t->failed || !data || !length || !timeout || timeout>300000) return -1;
    if (length>16384) length=16384;
    start=t->lower.now_ms(t->lower.context);if (start<t->last) { t->failed=1;return -1; }t->last=start;
    for (;;) {
        rc=drain(t,start,timeout);if (rc) { if (rc!=-2) t->failed=1;return rc; }
        if (!remaining(t,start,timeout)) return -2;
        result=writing?t->write(t->ssl,data,(int)length):t->read(t->ssl,data,(int)length);
        /* SSL has consumed plaintext. A lower timeout retains ciphertext and
         * must not ask the caller to submit that plaintext a second time. */
        if (result>0) { rc=drain(t,start,timeout);if (rc && rc!=-2) { t->failed=1;return rc; }return result; }
        error=t->get_error(t->ssl,result);
        if (error==6 && !writing) return 0;
        rc=pump(t,error,start,timeout);if (rc) { if (rc!=-2) t->failed=1;return rc; }
    }
}
static ptrdiff_t read_stream(void *p,uint8_t *data,size_t n,uint32_t timeout) { return transfer(p,data,n,timeout,0); }
static ptrdiff_t write_stream(void *p,const uint8_t *data,size_t n,uint32_t timeout) { return transfer(p,(void *)data,n,timeout,1); }
static uint64_t clock_stream(void *p) { struct cp_tls *t=p;return t->lower.now_ms(t->lower.context); }
int cp_tls_stream(struct cp_tls *t,mmi_ld_stream *out)
{ if (!t || !out || t->failed) return -1;memset(out,0,sizeof(*out));out->context=t;out->read=read_stream;out->write=write_stream;out->now_ms=clock_stream;out->close=dispose;return 0; }
struct cp_tls *cp_tls_open(const mmi_ld_stream *stream,const unsigned char *key,size_t key_length,
    const unsigned char *certificate,size_t certificate_length,const char *ssl_name,const char *crypto_name,
    uint32_t timeout,char *error,size_t capacity)
{
    struct cp_tls *t;void *key_bio=NULL,*cert_bio=NULL,*private_key=NULL,*cert=NULL;uint64_t start;int result,rc;
    static const char *ssl_names[]={"/usr/lib/libssl.so.1.0.0","/usr/lib/libssl.so.0.9.8","/usr/lib/libssl.so","/lib/libssl.so"};
    static const char *crypto_names[]={"/usr/lib/libcrypto.so.1.0.0","/usr/lib/libcrypto.so.0.9.8","/usr/lib/libcrypto.so","/lib/libcrypto.so"};
    size_t i;
    if (!stream || !stream->read || !stream->write || !stream->now_ms || !stream->close || !key || !certificate || !key_length || key_length>16384 || !certificate_length || certificate_length>16384 || !timeout || timeout>300000) { message(error,capacity,"invalid TLS arguments");return NULL; }
    t=calloc(1,sizeof(*t));if (!t) { stream->close(stream->context);message(error,capacity,"TLS allocation failed");return NULL; }t->lower=*stream;
    if (crypto_name) t->crypto_library=library_open(crypto_name);else for (i=0;i<sizeof(crypto_names)/sizeof(crypto_names[0]) && !t->crypto_library;++i) t->crypto_library=library_open(crypto_names[i]);
    if (ssl_name) t->ssl_library=library_open(ssl_name);else for (i=0;i<sizeof(ssl_names)/sizeof(ssl_names[0]) && !t->ssl_library;++i) t->ssl_library=library_open(ssl_names[i]);
    if (!t->ssl_library || !t->crypto_library) { message(error,capacity,"TLS libraries unavailable");goto failed; }
#define SSL(member,type,name) t->member=(type)symbol(t->ssl_library,name);if (!t->member) goto missing
#define CRYPTO(member,type,name) t->member=(type)symbol(t->crypto_library,name);if (!t->member) goto missing
    t->method=(const void *(*)(void))symbol(t->ssl_library,"TLS_client_method");
    if (!t->method) t->method=(const void *(*)(void))symbol(t->ssl_library,"TLSv1_2_client_method");
    if (!t->method) goto missing;
    SSL(context_new,void *(*)(const void *),"SSL_CTX_new");SSL(context_free,void (*)(void *),"SSL_CTX_free");
    SSL(context_ctrl,long (*)(void *,int,long,void *),"SSL_CTX_ctrl");SSL(context_verify,void (*)(void *,int,void *),"SSL_CTX_set_verify");
    SSL(use_key,int (*)(void *,void *),"SSL_CTX_use_PrivateKey");SSL(use_certificate,int (*)(void *,void *),"SSL_CTX_use_certificate");SSL(check_key,int (*)(const void *),"SSL_CTX_check_private_key");
    SSL(ssl_new,void *(*)(void *),"SSL_new");SSL(ssl_free,void (*)(void *),"SSL_free");SSL(set_bio,void (*)(void *,void *,void *),"SSL_set_bio");
    SSL(connect,int (*)(void *),"SSL_connect");SSL(get_error,int (*)(const void *,int),"SSL_get_error");SSL(read,int (*)(void *,void *,int),"SSL_read");SSL(write,int (*)(void *,const void *,int),"SSL_write");
    CRYPTO(memory_method,const void *(*)(void),"BIO_s_mem");CRYPTO(bio_new,void *(*)(const void *),"BIO_new");CRYPTO(bio_mem,void *(*)(const void *,int),"BIO_new_mem_buf");
    CRYPTO(bio_free,int (*)(void *),"BIO_free");CRYPTO(bio_ctrl,long (*)(void *,int,long,void *),"BIO_ctrl");CRYPTO(bio_read,int (*)(void *,void *,int),"BIO_read");CRYPTO(bio_write,int (*)(void *,const void *,int),"BIO_write");
    CRYPTO(pem_key,void *(*)(void *,void **,void *,void *),"PEM_read_bio_PrivateKey");CRYPTO(pem_certificate,void *(*)(void *,void **,void *,void *),"PEM_read_bio_X509");
    CRYPTO(key_free,void (*)(void *),"EVP_PKEY_free");CRYPTO(certificate_free,void (*)(void *),"X509_free");
#undef SSL
#undef CRYPTO
    { int (*initialize)(void)=(int (*)(void))symbol(t->ssl_library,"SSL_library_init");if (initialize && initialize()!=1) goto crypto_failed; }
    t->context=t->context_new(t->method());if (!t->context) goto crypto_failed;
    /* On modern generic methods, require TLS 1.2. An older explicit TLS1.2
     * method already fixes the protocol and may not support this control. */
    if (symbol(t->ssl_library,"TLS_client_method") && t->context_ctrl(t->context,123,0x0303,NULL)!=1) goto crypto_failed;
    t->context_verify(t->context,0,NULL);
    key_bio=t->bio_mem(key,(int)key_length);cert_bio=t->bio_mem(certificate,(int)certificate_length);
    if (!key_bio || !cert_bio) goto crypto_failed;
    private_key=t->pem_key(key_bio,NULL,(void *)no_password,NULL);cert=t->pem_certificate(cert_bio,NULL,NULL,NULL);
    if (!private_key || !cert || t->use_key(t->context,private_key)!=1 || t->use_certificate(t->context,cert)!=1 || t->check_key(t->context)!=1) goto crypto_failed;
    t->key_free(private_key);private_key=NULL;t->certificate_free(cert);cert=NULL;
    t->bio_free(key_bio);key_bio=NULL;t->bio_free(cert_bio);cert_bio=NULL;
    t->input=t->bio_new(t->memory_method());t->output=t->bio_new(t->memory_method());if (!t->input || !t->output) goto crypto_failed;
    t->ssl=t->ssl_new(t->context);if (!t->ssl) goto crypto_failed;t->set_bio(t->ssl,t->input,t->output);
    start=t->last=t->lower.now_ms(t->lower.context);
    for (;;) {
        if (!remaining(t,start,timeout)) { message(error,capacity,"TLS handshake timeout");goto failed; }
        result=t->connect(t->ssl);
        if (result==1) { if (drain(t,start,timeout)) goto handshake_failed;break; }
        rc=pump(t,t->get_error(t->ssl,result),start,timeout);
        if (rc) { message(error,capacity,rc==-2?"TLS handshake timeout":"TLS handshake or transport failed");goto failed; }
    }
    message(error,capacity,"USB Lockdown TLS established; peer certificate not authenticated");return t;
missing:message(error,capacity,"required TLS API unavailable");goto failed;
crypto_failed:message(error,capacity,"pairing identity or TLS initialization failed");goto failed;
handshake_failed:message(error,capacity,"TLS handshake output failed");
failed:
    if (private_key) t->key_free(private_key);if (cert) t->certificate_free(cert);
    if (key_bio) t->bio_free(key_bio);if (cert_bio) t->bio_free(cert_bio);
    dispose(t);return NULL;
}
