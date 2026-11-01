/* SPDX-License-Identifier: GPL-3.0-only. See native-carplay/PROVENANCE.md. */
#include "../include/cp_auth.h"
#include "protocol/iap2_csm.h"
#include <stdlib.h>
#include <string.h>

#define CERT_CAP 16384u
struct cp_auth {
    struct cp_identity_provider identity;
    cp_auth_send send;
    void *context;
    enum cp_auth_state state;
    int error;
    unsigned messages;
    uint64_t previous,deadline;
    unsigned char certificate[CERT_CAP],tx[CERT_CAP+10];
    size_t certificate_length;
};
static void erase(void *data,size_t length)
{ volatile unsigned char *p=data;while (length--) *p++=0; }
static int fail(struct cp_auth *a,int error)
{ a->state=CP_AUTH_FAILED;a->error=error;erase(a->tx,sizeof(a->tx));return error; }
static int time_check(struct cp_auth *a,uint64_t now)
{
    if (a->state==CP_AUTH_FAILED) return a->error;
    if (a->state==CP_AUTH_IDLE) return CP_AUTH_ORDER;
    if (now<a->previous) return fail(a,CP_AUTH_CLOCK);
    a->previous=now;
    if (a->state!=CP_AUTH_SUCCEEDED && now>=a->deadline) return fail(a,CP_AUTH_TIMEOUT);
    return 0;
}
struct cp_auth *cp_auth_create(const struct cp_identity_provider *p,cp_auth_send send,void *context)
{
    struct cp_auth *a;
    if (!p || !p->certificate || !p->sign_digest || !send) return NULL;
    a=calloc(1,sizeof(*a));if (!a) return NULL;
    a->identity=*p;a->send=send;a->context=context;return a;
}
void cp_auth_destroy(struct cp_auth *a)
{ if (a) { erase(a,sizeof(*a));free(a); } }
int cp_auth_start(struct cp_auth *a,uint64_t now,uint32_t timeout)
{
    size_t length=0;
    if (!a || !timeout || timeout>300000u) return CP_AUTH_ARGUMENT;
    if (a->state!=CP_AUTH_IDLE) return CP_AUTH_ORDER;
    a->previous=now;a->deadline=UINT64_MAX-now<timeout?UINT64_MAX:now+timeout;
    if (a->identity.certificate(a->identity.context,a->certificate,CERT_CAP,&length) || !length || length>CERT_CAP)
        return fail(a,CP_AUTH_PROVIDER);
    a->certificate_length=length;a->state=CP_AUTH_WAIT_CERT;return 0;
}
static int send_parameter(struct cp_auth *a,uint16_t message,const unsigned char *value,size_t length)
{
    size_t n=mmi_csm_param_encode(a->tx+6,sizeof(a->tx)-6,0,value,length);
    if (!n) return fail(a,CP_AUTH_MALFORMED);
    /* Write only the CSM header; avoid overlapping mmi_csm_encode input/output. */
    a->tx[0]=0x40;a->tx[1]=0x40;a->tx[2]=(unsigned char)((n+6)>>8);a->tx[3]=(unsigned char)(n+6);
    a->tx[4]=(unsigned char)(message>>8);a->tx[5]=(unsigned char)message;
    if (a->send(a->context,a->tx,n+6)) return fail(a,CP_AUTH_SEND);
    erase(a->tx,sizeof(a->tx));return 0;
}
int cp_auth_message(struct cp_auth *a,uint16_t message,const unsigned char *body,size_t length,uint64_t now)
{
    int rc;
    unsigned char signature[64];
    size_t offset=0,found=0,challenge_length=0,signature_length=0;
    const unsigned char *challenge=NULL,*value;
    uint16_t id;
    size_t size;
    if (!a || (!body && length) || length>65529u) return CP_AUTH_ARGUMENT;
    rc=time_check(a,now);if (rc) return rc;
    if (a->state==CP_AUTH_SUCCEEDED) return CP_AUTH_ORDER;
    if (++a->messages>16) return fail(a,CP_AUTH_ORDER);
    if (message==0xaa04) return fail(a,CP_AUTH_REJECTED);
    if (message==0xaa00) {
        if (length || (a->state!=CP_AUTH_WAIT_CERT && a->state!=CP_AUTH_WAIT_CHALLENGE)) return fail(a,CP_AUTH_ORDER);
        rc=send_parameter(a,0xaa01,a->certificate,a->certificate_length);
        if (!rc) a->state=CP_AUTH_WAIT_CHALLENGE;
        return rc;
    }
    if (message==0xaa02) {
        if (a->state!=CP_AUTH_WAIT_CHALLENGE) return fail(a,CP_AUTH_ORDER);
        while ((rc=mmi_csm_param_next(body,length,&offset,&id,&value,&size))>0) {
            if (id==0) { ++found;challenge=value;challenge_length=size; }
        }
        if (rc<0 || found!=1 || challenge_length!=32) return fail(a,CP_AUTH_MALFORMED);
        memset(signature,0,sizeof(signature));
        rc=a->identity.sign_digest(a->identity.context,challenge,challenge_length,signature,sizeof(signature),&signature_length);
        if (rc || signature_length!=64) { erase(signature,sizeof(signature));return fail(a,CP_AUTH_PROVIDER); }
        rc=send_parameter(a,0xaa03,signature,signature_length);erase(signature,sizeof(signature));
        if (!rc) a->state=CP_AUTH_WAIT_RESULT;
        return rc;
    }
    if (message==0xaa05) {
        if (a->state!=CP_AUTH_WAIT_RESULT || length) return fail(a,CP_AUTH_ORDER);
        a->state=CP_AUTH_SUCCEEDED;return 0;
    }
    return fail(a,CP_AUTH_ORDER);
}
int cp_auth_tick(struct cp_auth *a,uint64_t now) { return a?time_check(a,now):CP_AUTH_ARGUMENT; }
void cp_auth_cancel(struct cp_auth *a)
{ if (a && a->state!=CP_AUTH_SUCCEEDED && a->state!=CP_AUTH_FAILED) fail(a,CP_AUTH_CANCELLED); }
enum cp_auth_state cp_auth_state(const struct cp_auth *a) { return a?a->state:CP_AUTH_FAILED; }
int cp_auth_failure(const struct cp_auth *a) { return a?a->error:CP_AUTH_ARGUMENT; }
