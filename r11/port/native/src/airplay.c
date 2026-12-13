/* SPDX-License-Identifier: GPL-3.0-only. Transport-independent receiver control. */
#include "../include/cp_airplay.h"
#include "../include/cp_rtsp.h"
#include "../include/cp_control_cipher.h"
#include "../include/cp_sap.h"
#include <stdlib.h>
#include <string.h>
#define CAP 131584u
struct cp_airplay {
    struct cp_airplay_config c;struct cp_pairing *setup,*verify;struct cp_rtsp *rtsp;
    struct cp_control_cipher *cipher;struct cp_plist *request,*response;
    unsigned char *body,*wire;size_t body_length;uint64_t now,previous;
    int failed,closed,cleaned,ready,recording,secure_pending;unsigned setups;
};
static void cleanup(struct cp_airplay *s) { if (!s->cleaned) { s->cleaned=1;if (s->c.close) s->c.close(s->c.context); } }
static int fail(struct cp_airplay *s) { s->failed=1;cleanup(s);return -1; }
static int wire(void *v,const unsigned char *data,size_t n)
{ struct cp_airplay *s=v;return s->c.send(s->c.context,data,n); }
static int plaintext(void *v,const unsigned char *data,size_t n)
{ struct cp_airplay *s=v;return cp_rtsp_feed(s->rtsp,data,n); }
static int permitted(struct cp_airplay *s)
{ return cp_airplay_verified(s) && s->c.authorized && s->c.authorized(s->c.context)==1; }
int cp_airplay_playing(struct cp_airplay *s)
{ return s && s->recording && permitted(s); }
static int plist_body(struct cp_airplay *s)
{ return cp_plist_binary(s->response,s->body,CAP,&s->body_length); }
static int route(void *context,const struct cp_rtsp_request *r)
{
    struct cp_airplay *s=context;unsigned status=200;size_t written=0;const char *type=NULL;
    unsigned char read[32],write[32];int finish=0,rc;
    s->body_length=0;
    if (s->closed || s->failed) return -1;
    if (!strcmp(r->method,"OPTIONS")) { /* bounded empty capability probe */ }
    else if (!strcmp(r->method,"POST") && (!strcmp(r->path,"/pair-setup") || !strcmp(r->path,"/pair-verify"))) {
        if (s->cipher) return fail(s);
        rc=!strcmp(r->path,"/pair-setup")?cp_pairing_handle(s->setup,r->body,r->length,s->body,CAP,&s->body_length,s->now):cp_pairing_handle(s->verify,r->body,r->length,s->body,CAP,&s->body_length,s->now);
        if (rc) return fail(s);type="application/pairing+tlv8";
        if (!strcmp(r->path,"/pair-verify") && cp_pairing_complete(s->verify)) s->secure_pending=1;
    } else if (!strcmp(r->method,"POST") && !strcmp(r->path,"/auth-setup")) {
        if (cp_sap_respond(&s->c.identity,s->c.crypto_library,r->body,r->length,s->body,CAP,&s->body_length)) return fail(s);type="application/octet-stream";
    } else if ((!strcmp(r->method,"GET") || !strcmp(r->method,"POST")) && !strcmp(r->path,"/info")) {
        cp_plist_init(s->response);
        if (!s->c.info) status=501;else if (s->c.info(s->c.context,s->response) || plist_body(s)) return fail(s);else type="application/x-apple-binary-plist";
    } else if (!strcmp(r->method,"SETUP")) {
        if (!permitted(s)) status=400;
        else if (!s->c.setup || s->setups>=8) status=501;
        else if (cp_plist_parse(s->request,r->body,r->length) || !s->request->count || s->request->nodes[0].kind!=CP_P_DICT) status=400;
        else {
            cp_plist_init(s->response);
            if (s->c.setup(s->c.context,s,s->request,s->response) || plist_body(s)) return fail(s);
            ++s->setups;s->ready=1;type="application/x-apple-binary-plist";
        }
    } else if (!strcmp(r->method,"RECORD")) {
        if (!permitted(s) || !s->ready) status=400;
        else if (!s->recording) { if (!s->c.record) status=501;else if (s->c.record(s->c.context)) return fail(s);else s->recording=1; }
    } else if (!strcmp(r->method,"POST") && !strcmp(r->path,"/feedback")) {
        /* No microphone clock statistics. */
        if (!permitted(s) || !s->ready) status=400;
    } else if (!strcmp(r->method,"GET_PARAMETER") && !r->length) {
        if (!permitted(s) || !s->ready) status=400;
    } else if (!strcmp(r->method,"TEARDOWN")) {
        int partial = r->length && permitted(s) && s->c.stop_music &&
            !cp_plist_parse(s->request,r->body,r->length) &&
            s->c.stop_music(s->c.context,s->request);
        if (!partial) { cleanup(s);s->ready=s->recording=0;finish=1; }
    }
    else status=501;
    if (status!=200) { s->body_length=0;type=NULL; }
    if (cp_rtsp_response(r,status,type,s->body,s->body_length,s->wire,CAP,&written)) return fail(s);
    rc=s->cipher?cp_control_cipher_send(s->cipher,s->wire,written):wire(s,s->wire,written);if (rc) return fail(s);
    /* M4 is plaintext. Only bytes AFTER its complete response use control AEAD. */
    if (s->secure_pending) {
        if (cp_pairing_keys(s->verify,read,write)) return fail(s);
        s->cipher=cp_control_cipher_create(read,write,plaintext,wire,s);memset(read,0,32);memset(write,0,32);
        s->secure_pending=0;if (!s->cipher) return fail(s);
    }
    if (finish) s->closed=1;return 0;
}
struct cp_airplay *cp_airplay_create(const struct cp_airplay_config *c,uint64_t now)
{
    struct cp_airplay *s;if (!c || !c->send) return NULL;s=calloc(1,sizeof(*s));if (!s) return NULL;s->c=*c;s->previous=s->now=now;
    s->body=malloc(CAP);s->wire=malloc(CAP);s->request=malloc(sizeof(*s->request));s->response=malloc(sizeof(*s->response));
    s->setup=cp_pairing_create(CP_PAIR_SETUP,c->seed,c->identifier,c->identifier_length,&c->store,c->crypto_library,now);
    s->verify=cp_pairing_create(CP_PAIR_VERIFY,c->seed,c->identifier,c->identifier_length,&c->store,c->crypto_library,now);
    s->rtsp=cp_rtsp_create(route,s);if (!s->body || !s->wire || !s->request || !s->response || !s->setup || !s->verify || !s->rtsp) { cp_airplay_destroy(s);return NULL; }return s;
}
int cp_airplay_tick(struct cp_airplay *s,uint64_t now)
{ if (!s || s->failed || s->closed) return -1;if (now<s->now || now-s->previous>=30000) return fail(s);s->now=now;return 0; }
int cp_airplay_feed(struct cp_airplay *s,const unsigned char *data,size_t n,uint64_t now)
{
    int rc;if (cp_airplay_tick(s,now) || (!data && n) || n>262144) return -1;s->previous=now;
    while (n) {
        /* The exact encryption transition may occur midway through this input. */
        if (s->cipher) { rc=cp_control_cipher_feed(s->cipher,data,n);n=0; }
        else { rc=cp_rtsp_feed(s->rtsp,data++,1);--n; }
        if (rc) return fail(s);if (s->closed && n) return fail(s);
    }return 0;
}
int cp_airplay_eof(struct cp_airplay *s)
{ int rc;if (!s || s->failed) return -1;if (s->closed) return 0;rc=(s->cipher?cp_control_cipher_eof(s->cipher):0) || cp_rtsp_eof(s->rtsp);s->closed=1;cleanup(s);if (rc) { s->failed=1;return -1; }return 0; }
int cp_airplay_verified(const struct cp_airplay *s) { return s && !s->failed && !s->closed && s->cipher && cp_pairing_complete(s->verify); }
int cp_airplay_event_keys(struct cp_airplay *s,unsigned char read_key[32],unsigned char write_key[32])
{ return !permitted(s)?-1:cp_pairing_event_keys(s->verify,read_key,write_key); }
int cp_airplay_stream_key(struct cp_airplay *s,uint64_t id,int from_phone,unsigned char out[32])
{ return !permitted(s)?-1:cp_pairing_stream_key(s->verify,id,from_phone,out); }
void cp_airplay_destroy(struct cp_airplay *s)
{
    if (!s) return;cleanup(s);cp_rtsp_destroy(s->rtsp);cp_control_cipher_destroy(s->cipher);cp_pairing_destroy(s->setup);cp_pairing_destroy(s->verify);
    if (s->body) { memset(s->body,0,CAP);free(s->body); }if (s->wire) { memset(s->wire,0,CAP);free(s->wire); }
    if (s->request) { memset(s->request,0,sizeof(*s->request));free(s->request); }if (s->response) { memset(s->response,0,sizeof(*s->response));free(s->response); }memset(s,0,sizeof(*s));free(s);
}
