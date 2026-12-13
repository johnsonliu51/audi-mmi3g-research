/* SPDX-License-Identifier: GPL-3.0-only. DiPlay-compatible Lockdown/CarKit flow. */
#include "../include/cp_lockdown.h"
#include "../include/cp_tls.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static int add_text(struct cp_plist *p,int parent,const char *key,const char *text)
{ if (cp_plist_key(p,parent,key)<0) return -1;return cp_plist_add(p,parent,CP_P_STRING,text,strlen(text),0)<0?-1:0; }
static int request(struct cp_plist *p,const char *name)
{ cp_plist_init(p);if (cp_plist_add(p,-1,CP_P_DICT,NULL,0,0)<0) return -1;return add_text(p,0,"Label","MMI3G-Native") || add_text(p,0,"Request",name)?-1:0; }
static int equals(const struct cp_plist *p,int id,const char *s)
{ size_t n;const unsigned char *b=cp_plist_bytes(p,id,&n);return b && p->nodes[id].kind==CP_P_STRING && n==strlen(s) && !memcmp(s,b,n); }
static int remote_error(const struct cp_plist *p)
{
    int id=cp_plist_find(p,0,"Error");if (id<0) return 0;
    if (equals(p,id,"PairingDialogResponsePending")) return CP_LD_PENDING;
    if (equals(p,id,"UserDeniedPairing")) return CP_LD_DENIED;
    if (equals(p,id,"PasswordProtected")) return CP_LD_LOCKED;
    return CP_LD_REMOTE;
}
int cp_ld_request(mmi_ld_channel *channel,const struct cp_plist *req,struct cp_plist *response,uint32_t timeout)
{
    unsigned char *buffer;size_t n,length;int rc,id,expected;uint64_t start,now;const unsigned char *a,*b;
    if (!channel || channel->closed || !response || !timeout || timeout>300000) return -1;
    buffer=malloc(131072);if (!buffer) return -1;start=channel->stream.now_ms(channel->stream.context);
    rc=cp_plist_xml(req,buffer,131072,&n);if (rc) goto done;
    rc=mmi_ld_send(channel,buffer,n,timeout);if (rc) goto done;
    now=channel->stream.now_ms(channel->stream.context);if (now<start || now-start>=timeout) { rc=MMI_LD_TIMEOUT;goto done; }
    expected=cp_plist_find(req,0,"Request");
    if (channel->stream.pair_sent && equals(req,expected,"Pair")) {
        rc=channel->stream.pair_sent(channel->stream.context,timeout-(uint32_t)(now-start));
        if (rc) goto done;
        now=channel->stream.now_ms(channel->stream.context);
        if (now<start || now-start>=timeout) { rc=MMI_LD_TIMEOUT;goto done; }
    }
    rc=mmi_ld_receive(channel,buffer,131072,&n,timeout-(uint32_t)(now-start));if (rc) goto done;
    if (cp_plist_parse(response,buffer,n) || response->nodes[0].kind!=CP_P_DICT) { rc=CP_LD_MALFORMED;goto done; }
    id=cp_plist_find(response,0,"Request");
    a=cp_plist_bytes(response,id,&n);b=cp_plist_bytes(req,expected,&length);
    if (!a || !b || response->nodes[id].kind!=CP_P_STRING || req->nodes[expected].kind!=CP_P_STRING || n!=length || memcmp(a,b,n)) { rc=CP_LD_MALFORMED;goto done; }
    rc=remote_error(response);
    if (!rc && equals(req,expected,"Pair")) {
        id=cp_plist_find(response,0,"Result");
        if (id>=0 && !equals(response,id,"Success")) rc=CP_LD_REMOTE;
    }
done:
    if (rc<0) mmi_ld_close(channel);
    memset(buffer,0,131072);free(buffer);return rc;
}
int cp_ld_get_value(mmi_ld_channel *channel,const char *key,struct cp_plist *response,uint32_t timeout)
{
    struct cp_plist *req;int rc;if (!key || !*key || strlen(key)>128) return -1;
    req=malloc(sizeof(*req));if (!req) return -1;
    if (request(req,"GetValue") || add_text(req,0,"Key",key)) { free(req);return -1; }
    rc=cp_ld_request(channel,req,response,timeout);memset(req,0,sizeof(*req));free(req);
    if (!rc && cp_plist_find(response,0,"Value")<0) return CP_LD_MALFORMED;return rc;
}
int cp_ld_product_type(mmi_ld_channel *channel,char model[33],uint32_t timeout)
{
    struct cp_plist *response;
    const unsigned char *value;
    size_t length,i;
    int id,rc;
    if(!model)return CP_LD_MALFORMED;
    model[0]=0;
    response=malloc(sizeof *response);
    if(!response)return -1;
    rc=cp_ld_get_value(channel,"ProductType",response,timeout);
    if(rc)goto done;
    rc=CP_LD_MALFORMED;
    id=cp_plist_find(response,0,"Value");
    if(id<0 || response->nodes[id].kind!=CP_P_STRING)goto done;
    value=cp_plist_bytes(response,id,&length);
    if(!value || length<9 || length>32 || memcmp(value,"iPhone",6))goto done;
    i=6;
    while(i<length && value[i]>='0' && value[i]<='9')i++;
    if(i==6 || i+1>=length || value[i++]!=',')goto done;
    for(;i<length;i++)if(value[i]<'0' || value[i]>'9')goto done;
    memcpy(model,value,length);model[length]=0;rc=0;
done:
    free(response);return rc;
}
static int clone(struct cp_plist *out,int parent,const struct cp_plist *source,int node,unsigned depth)
{
    const struct cp_plist_node *n;int id,child;
    if (node<0 || (unsigned)node>=source->count || depth>16) return -1;n=&source->nodes[node];
    id=cp_plist_add(out,parent,n->kind,source->bytes+n->offset,n->length,n->integer);if (id<0) return -1;out->nodes[id].real=n->real;
    for (child=n->child;child>=0;child=source->nodes[child].next) if (clone(out,id,source,child,depth+1)<0) return -1;return id;
}
int cp_ld_set_host_buid(mmi_ld_channel *channel,const unsigned char *value,size_t length,
                        struct cp_plist *response,uint32_t timeout)
{
    struct cp_plist *req;
    int rc = CP_LD_MALFORMED;
    if (!value || !length || length > 128) return rc;
    req = malloc(sizeof *req);
    if (!req) return -1;
    if (!request(req,"SetValue") && !add_text(req,0,"Key","UntrustedHostBUID") &&
        cp_plist_put(req,0,"Value",CP_P_STRING,value,length,0) >= 0)
        rc = cp_ld_request(channel,req,response,timeout);
    free(req);
    return rc;
}
static int set_record_buid(mmi_ld_channel *channel,const struct cp_plist *pair,
                           struct cp_plist *response,uint32_t timeout)
{
    int id = cp_plist_find(pair,0,"SystemBUID");
    size_t length;
    const unsigned char *value = cp_plist_bytes(pair,id,&length);
    if (!value || pair->nodes[id].kind != CP_P_STRING) return CP_LD_MALFORMED;
    return cp_ld_set_host_buid(channel,value,length,response,timeout);
}
static int send_pair(mmi_ld_channel *channel,const struct cp_plist *pair,struct cp_plist *response,uint32_t timeout)
{
    static const char *fields[]={"DeviceCertificate","HostCertificate","HostID","RootCertificate","SystemBUID"};
    struct cp_plist *req;int rc=-1,dict,options,id;unsigned i;
    if (!channel || !pair || !response || !timeout || timeout>300000) return -1;
    for (i=0;i<5;++i) {
        id=cp_plist_find(pair,0,fields[i]);if (id<0 || pair->nodes[id].kind!=(i==2 || i==4?CP_P_STRING:CP_P_DATA) || !pair->nodes[id].length || pair->nodes[id].length>16384) return -1;
    }
    req=malloc(sizeof(*req));if (!req) return -1;
    rc=-1;if (request(req,"Pair") || add_text(req,0,"ProtocolVersion","2") || cp_plist_key(req,0,"PairRecord")<0) goto done;
    dict=cp_plist_add(req,0,CP_P_DICT,NULL,0,0);if (dict<0) goto done;
    for (i=0;i<5;++i) {
        id=cp_plist_find(pair,0,fields[i]);if (id<0 || pair->nodes[id].kind!=(i==2 || i==4?CP_P_STRING:CP_P_DATA) || !pair->nodes[id].length || pair->nodes[id].length>16384 || cp_plist_key(req,dict,fields[i])<0 || clone(req,dict,pair,id,0)<0) goto done;
    }
    if (cp_plist_key(req,0,"PairingOptions")<0) goto done;options=cp_plist_add(req,0,CP_P_DICT,NULL,0,0);
    if (options<0 || cp_plist_key(req,options,"ExtendedPairingErrors")<0 || cp_plist_add(req,options,CP_P_BOOL,NULL,0,1)<0) goto done;
    rc=cp_ld_request(channel,req,response,timeout);
done:
    memset(req,0,sizeof(*req));free(req);return rc;
}
int cp_ld_pair(mmi_ld_channel *channel,const struct cp_plist *pair,struct cp_plist *response,uint32_t timeout)
{
    uint64_t start,now;
    int rc;
    if (!channel || !pair || !response || !timeout || timeout>300000) return -1;
    start=channel->stream.now_ms(channel->stream.context);
    rc=set_record_buid(channel,pair,response,timeout);
    if (rc) return rc;
    now=channel->stream.now_ms(channel->stream.context);
    if (now<start || now-start>=timeout) return MMI_LD_TIMEOUT;
    return send_pair(channel,pair,response,timeout-(uint32_t)(now-start));
}
int cp_phone_pair_check_wait(struct cp_phone *phone,const struct cp_plist *pair,int enroll,uint32_t pair_wait_ms)
{
    mmi_ld_stream stream;mmi_ld_channel channel;struct cp_plist *response;
    const unsigned char *expected,*actual;size_t en,an;int id,rc;
    if(!phone||!pair||(enroll!=0&&enroll!=1)||!pair_wait_ms||pair_wait_ms>60000u)return CP_LD_MALFORMED;
    id=cp_plist_find(pair,0,"DevicePublicKey");expected=cp_plist_bytes(pair,id,&en);
    if(!expected||pair->nodes[id].kind!=CP_P_DATA||en<128||en>16384)return CP_LD_MALFORMED;
    response=malloc(sizeof *response);if(!response)return -1;
    memset(&stream,0,sizeof stream);memset(&channel,0,sizeof channel);channel.closed=1;
    rc=cp_phone_connect(phone,62078,5000,&stream);if(rc)goto done;
    rc=mmi_ld_init(&channel,&stream,131072);if(rc){stream.close(stream.context);goto done;}
    if (enroll) {
        rc=set_record_buid(&channel,pair,response,5000);
        if (rc) goto done;
    }
    rc=cp_ld_get_value(&channel,"DevicePublicKey",response,8000);
    if(rc){printf("pair_recheck_query=%d\n",rc);goto done;}
    id=cp_plist_find(response,0,"Value");actual=cp_plist_bytes(response,id,&an);
    if(!actual||response->nodes[id].kind!=CP_P_DATA||an!=en||memcmp(actual,expected,en)){rc=CP_LD_MALFORMED;goto done;}
    if(enroll){
        uint64_t began=channel.stream.now_ms(channel.stream.context),ended;
        puts("pair_device_key_match=1");
        printf("pair_request_wait_ms=%lu\n",(unsigned long)pair_wait_ms);
        rc=send_pair(&channel,pair,response,pair_wait_ms);
        /* A failed request can already have released the stream context. */
        if (channel.closed) printf("pair_request_result=%d channel_closed=1\n",rc);
        else {
            ended=channel.stream.now_ms(channel.stream.context);
            printf("pair_request_result=%d elapsed_ms=%lu\n",rc,(unsigned long)(ended>=began?ended-began:0));
        }
    }
done:
    mmi_ld_close(&channel);memset(response,0,sizeof *response);free(response);return rc;
}
int cp_phone_pair_check(struct cp_phone *phone,const struct cp_plist *pair,int enroll)
{ return cp_phone_pair_check_wait(phone,pair,enroll,5000u); }
struct cp_carkit { mmi_ld_channel lockdown;mmi_ld_stream service; };
static ptrdiff_t service_read(void *p,uint8_t *b,size_t n,uint32_t timeout) { struct cp_carkit *c=p;return c->service.read(c->service.context,b,n,timeout); }
static ptrdiff_t service_write(void *p,const uint8_t *b,size_t n,uint32_t timeout) { struct cp_carkit *c=p;return c->service.write(c->service.context,b,n,timeout); }
static uint64_t service_clock(void *p) { struct cp_carkit *c=p;return c->service.now_ms(c->service.context); }
static void service_close(void *p)
{ struct cp_carkit *c=p;if (c->service.close) c->service.close(c->service.context);mmi_ld_close(&c->lockdown);memset(c,0,sizeof(*c));free(c); }
static int add_identity(struct cp_plist *req,const struct cp_plist *record,const char *key)
{ int id=cp_plist_find(record,0,key);if (id<0 || record->nodes[id].kind!=CP_P_STRING || !record->nodes[id].length || record->nodes[id].length>128 || cp_plist_key(req,0,key)<0) return -1;return clone(req,0,record,id,0)<0?-1:0; }
int cp_carkit_open(struct cp_phone *phone,const struct cp_plist *pair,const char *ssl,const char *crypto,mmi_ld_stream *out,char *error,size_t capacity)
{
    struct cp_carkit *c=NULL;struct cp_plist *req=NULL,*response=NULL;struct cp_tls *tls;mmi_ld_stream stream;
    const unsigned char *key,*cert;size_t kn,cn;int id,rc=-1,service_ssl;uint16_t port;
    if (!phone || !pair || !out) return -1;
    id=cp_plist_find(pair,0,"RootPrivateKey");key=cp_plist_bytes(pair,id,&kn);if (!key || !kn || kn>16384 || pair->nodes[id].kind!=CP_P_DATA) return -1;
    id=cp_plist_find(pair,0,"RootCertificate");cert=cp_plist_bytes(pair,id,&cn);if (!cert || !cn || cn>16384 || pair->nodes[id].kind!=CP_P_DATA) return -1;
    c=calloc(1,sizeof(*c));if (c) c->lockdown.closed=1;
    req=malloc(sizeof(*req));response=malloc(sizeof(*response));if (!c || !req || !response) goto done;
    if (cp_phone_connect(phone,62078,5000,&stream)) goto done;
    if (mmi_ld_init(&c->lockdown,&stream,131072)) { stream.close(stream.context);goto done; }
    puts("lockdown_step=start_session");
    if (request(req,"StartSession") || add_identity(req,pair,"HostID") || add_identity(req,pair,"SystemBUID") || cp_ld_request(&c->lockdown,req,response,5000)) goto done;
    id=cp_plist_find(response,0,"EnableSessionSSL");if (id<0 || response->nodes[id].kind!=CP_P_BOOL || !response->nodes[id].integer) goto done;
    if (mmi_ld_detach(&c->lockdown,&stream)) goto done;
    puts("lockdown_step=session_tls");
    tls=cp_tls_open(&stream,key,kn,cert,cn,ssl,crypto,5000,error,capacity);if (!tls) goto done;
    if (cp_tls_stream(tls,&stream)) goto done;
    if (mmi_ld_init(&c->lockdown,&stream,131072)) { stream.close(stream.context);goto done; }
    puts("lockdown_step=start_carkit_service");
    if (request(req,"StartService") || add_text(req,0,"Service","com.apple.carkit.service") || cp_ld_request(&c->lockdown,req,response,5000)) goto done;
    id=cp_plist_find(response,0,"Port");if (id<0 || response->nodes[id].kind!=CP_P_UINT || !response->nodes[id].integer || response->nodes[id].integer>65535) goto done;port=(uint16_t)response->nodes[id].integer;
    service_ssl=0;id=cp_plist_find(response,0,"EnableServiceSSL");if (id>=0) { if (response->nodes[id].kind!=CP_P_BOOL) goto done;service_ssl=!!response->nodes[id].integer; }
    puts("lockdown_step=connect_carkit");
    if (cp_phone_connect(phone,port,5000,&stream)) goto done;
    if (service_ssl) { tls=cp_tls_open(&stream,key,kn,cert,cn,ssl,crypto,5000,error,capacity);if (!tls) goto done;if (cp_tls_stream(tls,&stream)) goto done; }
    c->service=stream;memset(out,0,sizeof(*out));out->context=c;out->read=service_read;out->write=service_write;out->now_ms=service_clock;out->close=service_close;c=NULL;rc=0;
done:
    if (c) service_close(c);if (req) { memset(req,0,sizeof(*req));free(req); }if (response) { memset(response,0,sizeof(*response));free(response); }return rc;
}
