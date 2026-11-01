/* TEST ONLY: synthetic identity and deterministic accessory seed. */
#include "../include/cp_wired.h"
#include "../include/cp_io.h"
#include "../include/cp_airplay.h"
#include "../include/cp_carkit_control.h"
#include "protocol/iap2_csm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <io.h>
#include <fcntl.h>
static int cert(void *v,unsigned char *out,size_t cap,size_t *n) { (void)v;assert(cap>4);memcpy(out,"TEST",4);*n=4;return 0; }
static int sign(void *v,const unsigned char *in,size_t n,unsigned char *out,size_t cap,size_t *written) { (void)v;(void)in;assert(n==32 && cap>=64);memset(out,0x42,64);*written=64;return 0; }
static struct cp_wired *wired(void)
{ struct cp_wired_config c;memset(&c,0,sizeof(c));c.name="MMI";c.model="Development";c.manufacturer="Local";c.serial="TEST";c.firmware="0.3";c.hardware="K0742";c.usb_interface=1;c.identity.certificate=cert;c.identity.sign_digest=sign;return cp_wired_create(&c,1); }
static void drain(struct cp_wired *w,unsigned message)
{ const unsigned char *p,*v;size_t n,offset=0,length;uint16_t id;int rc;assert(cp_wired_take(w,&p,&n)==1 && n>=6 && (((unsigned)p[4]<<8)|p[5])==message);if (message==0x1d01) { while ((rc=mmi_csm_param_next(p+6,n-6,&offset,&id,&v,&length))>0) assert(id!=10);assert(rc==0); }assert(!cp_wired_consume(w)); }
static void authenticate(struct cp_wired *w)
{ unsigned char challenge[36]={0,36,0,0};assert(!cp_wired_message(w,0x1d00,NULL,0,2));drain(w,0x1d01);assert(!cp_wired_message(w,0x1d02,NULL,0,3));assert(!cp_wired_message(w,0xaa00,NULL,0,4));drain(w,0xaa01);assert(!cp_wired_message(w,0xaa02,challenge,36,5));drain(w,0xaa03);assert(!cp_wired_message(w,0xaa05,NULL,0,6));assert(cp_wired_state(w)==CP_W_AVAILABLE); }
/* Independent scripted peer framing, not a second instance of the link code. */
struct peer { unsigned char input[8192],output[8192];size_t in_n,out_n;unsigned seq,ack,mode;uint64_t time; };
static unsigned char checksum(const unsigned char *p,size_t n) { unsigned v=0;while (n--) v+=*p++;return (unsigned char)(0-v); }
static void peer_frame(struct peer *p,unsigned control,unsigned session,const unsigned char *body,size_t n)
{ unsigned char *b=p->input+p->in_n;size_t total=9+(n?n+1:0);assert(total+p->in_n<sizeof(p->input));b[0]=255;b[1]=90;b[2]=(unsigned char)(total>>8);b[3]=(unsigned char)total;b[4]=(unsigned char)control;b[5]=(unsigned char)p->seq;b[6]=(unsigned char)p->ack;b[7]=(unsigned char)session;b[8]=checksum(b,8);if (n) { memcpy(b+9,body,n);b[9+n]=checksum(body,n); }p->in_n+=total; }
static void peer_message(struct peer *p,unsigned id,const unsigned char *body,size_t n)
{ unsigned char frame[2048];size_t k=mmi_csm_encode(frame,sizeof(frame),(uint16_t)id,body,n);assert(k);++p->seq;peer_frame(p,0x40,10,frame,k); }
static void host_frame(struct peer *p,const unsigned char *b,size_t n)
{
    static const unsigned char syn[]={1,1,255,255,15,160,1,244,4,1,10,0,1};unsigned id;unsigned char challenge[36]={0,36,0,0};
    p->ack=b[5];if (b[4]&0x80) { p->seq=50;peer_frame(p,0xc0,0,syn,sizeof(syn));peer_message(p,p->mode==7?0xaa00:0x1d00,NULL,0);return; }
    if (n<=15 || b[7]!=10) return;id=((unsigned)b[13]<<8)|b[14];
    if (id==0x1d01) { peer_message(p,p->mode==1?0x1d03:0x1d02,NULL,0);if (p->mode!=1 && p->mode!=7) peer_message(p,0xaa00,NULL,0); }
    else if (id==0xaa01) peer_message(p,0xaa02,challenge,sizeof(challenge));
    else if (id==0xaa03) { peer_message(p,0xaa05,NULL,0);if (p->mode==7) peer_message(p,0x1d00,NULL,0); }else assert(0);
}
static ptrdiff_t peer_write(void *v,const unsigned char *b,size_t n,uint32_t timeout)
{
    struct peer *p=v;size_t total,used=n;assert(timeout && timeout<=1000);if (p->mode==6) return -1;if (p->mode==5 && used>3) used=3;
    assert(p->out_n+used<sizeof(p->output));memcpy(p->output+p->out_n,b,used);p->out_n+=used;
    for (;;) {
        if (p->out_n>=6 && !memcmp(p->output,"\xff\x55\x02\x00\xee\x10",6)) { memmove(p->output,p->output+6,p->out_n-6);p->out_n-=6; }
        if (p->out_n<9) break;assert(p->output[0]==255 && p->output[1]==90);total=((unsigned)p->output[2]<<8)|p->output[3];if (total>p->out_n) break;
        assert(checksum(p->output,9)==0);host_frame(p,p->output,total);memmove(p->output,p->output+total,p->out_n-total);p->out_n-=total;
    }return (ptrdiff_t)used;
}
static ptrdiff_t peer_read(void *v,unsigned char *out,size_t cap,uint32_t timeout)
{ struct peer *p=v;size_t n;++p->time;if (p->mode==2) return 0;if (p->mode==3) { p->time+=timeout;return -2; }if (!p->in_n) { p->time+=timeout;return -2; }n=p->in_n;if (n>cap) n=cap;if (n>7) n=7;memcpy(out,p->input,n);memmove(p->input,p->input+n,p->in_n-n);p->in_n-=n;return (ptrdiff_t)n; }
static uint64_t peer_now(void *v) { return ((struct peer *)v)->time; }
static int peer_cancel(void *v) { return ((struct peer *)v)->mode==4; }
static void transport_tests(void)
{
    struct peer peer;struct cp_wired_config c;mmi_ld_stream s;enum cp_wired_state state;unsigned i;int rc;
    memset(&c,0,sizeof(c));c.name="MMI";c.model="TEST";c.manufacturer="Local";c.serial="TEST";c.firmware="0.3";c.hardware="TEST";c.usb_interface=1;c.identity.certificate=cert;c.identity.sign_digest=sign;
    for (i=0;i<8;++i) { memset(&peer,0,sizeof(peer));peer.mode=i;peer.time=1;memset(&s,0,sizeof(s));s.context=&peer;s.read=peer_read;s.write=peer_write;s.now_ms=peer_now;rc=cp_carkit_control(&s,&c,2000,peer_cancel,&peer,&state);assert((i==0 || i==5 || i==7)?(!rc && state==CP_W_AVAILABLE):rc<0); }
    puts("PASS carkit_stream_scenarios=8 both_identification_and_authentication_first_fragmentation_recovery");
}
static void units(void)
{
    struct cp_wired *w;const unsigned char *p;size_t n;unsigned char key[32]={0},yes[]={0,9,0,0,0,5,0,0,1},no[]={0,9,0,0,0,5,0,0,0};
    struct cp_knob k;unsigned char report[4],input[]={0,128,255,127,1,0,255,255},out[16];
    w=wired();assert(w);assert(cp_wired_endpoint(w,"fe80::::1234",7000,key,"366.0")<0);assert(cp_wired_endpoint(w,"fe80::1%usb0",7000,key,"366.0")<0);assert(cp_wired_endpoint(w,"fe80:1:2:3",7000,key,"366.0")<0);assert(!cp_wired_endpoint(w,"fe80::1234",7000,key,"366.0"));assert(cp_wired_message(w,0x4300,yes,9,2)<0);cp_wired_destroy(w);
    w=wired();authenticate(w);assert(!cp_wired_message(w,0x4300,yes,9,7));assert(!cp_wired_take(w,&p,&n));assert(!cp_wired_endpoint(w,"fe80::1234",7000,key,"366.0"));assert(cp_wired_state(w)==CP_W_STARTED);drain(w,0x4301);assert(!cp_wired_message(w,0x4300,yes,9,8) && !cp_wired_take(w,&p,&n));assert(!cp_wired_message(w,0x4300,no,9,9));assert(!cp_wired_message(w,0x4300,yes,9,10));drain(w,0x4301);cp_wired_close(w);assert(cp_wired_take(w,&p,&n)<0);cp_wired_destroy(w);
    w=wired();assert(cp_wired_tick(w,30001)<0);cp_wired_destroy(w);
    w=wired();assert(!cp_wired_message(w,0x1d00,NULL,0,2));assert(cp_wired_message(w,0x1d03,NULL,0,3)<0);cp_wired_destroy(w);
    w=wired();assert(!cp_wired_message(w,0x1d00,NULL,0,2));drain(w,0x1d01);assert(!cp_wired_message(w,0x1d02,NULL,0,3));assert(cp_wired_message(w,0xaa04,NULL,0,4)<0);cp_wired_destroy(w);
    w=wired();authenticate(w);assert(cp_wired_message(w,0x4300,yes,8,7)<0);cp_wired_destroy(w);
    w=wired();assert(cp_wired_tick(w,0)<0);cp_wired_destroy(w);
    w=wired();assert(!cp_wired_message(w,0xaa00,NULL,0,2));drain(w,0xaa01);assert(cp_wired_message(w,0xaa05,NULL,0,3)<0);cp_wired_destroy(w);
    w=wired();assert(!cp_wired_message(w,0xaa00,NULL,0,2));drain(w,0xaa01);assert(cp_wired_message(w,0x4300,yes,9,3)<0);cp_wired_destroy(w);
    memset(&k,0,sizeof(k));assert(!cp_knob_begin(&k,3));assert(!cp_knob_report(&k,3,CP_K_SELECT,-7,report) && report[0]==1 && report[3]==249);assert(cp_knob_report(&k,2,0,1,report)<0);assert(cp_knob_report(&k,3,0,128,report)<0);assert(!cp_knob_end(&k,report) && !memcmp(report,"\0\0\0\0",4));assert(cp_knob_report(&k,3,0,0,report)<0);
    assert(!cp_pcm16_convert(input,8,2,0,out,sizeof(out),1,1,&n) && n==4 && !memcmp(out,"\0\0\0\0",4));
    assert(!cp_pcm16_convert(input,8,2,0,out,sizeof(out),2,1,&n) && n==8 && out[0]==128 && out[1]==0 && out[2]==127 && out[3]==255);
    assert(cp_pcm16_convert(input,7,2,0,out,sizeof(out),1,0,&n)<0);assert(cp_pcm16_convert(input,8,2,0,input,8,2,0,&n)<0);assert(cp_pcm16_convert(input,8,2,0,out,3,1,0,&n)<0);
    puts("PASS wired_identification_auth_endpoint_recovery_and_io");
}
struct context { unsigned char public[32];int authorized,closes,records,setups; };
static int lookup(void *v,const unsigned char *id,size_t n,unsigned char key[32]) { struct context *c=v;if (n!=10 || memcmp(id,"controller",10)) return -1;memcpy(key,c->public,32);return 0; }
static int save(void *v,const unsigned char *id,size_t n,const unsigned char key[32]) { (void)v;(void)id;(void)n;(void)key;return 0; }
static int send_packet(void *v,const unsigned char *data,size_t n)
{ unsigned char b[4];(void)v;b[0]=(unsigned char)(n>>24);b[1]=(unsigned char)(n>>16);b[2]=(unsigned char)(n>>8);b[3]=(unsigned char)n;assert(fwrite(b,1,4,stdout)==4 && fwrite(data,1,n,stdout)==n);fflush(stdout);return 0; }
static int authorized(void *v) { return ((struct context *)v)->authorized; }
static int info(void *v,struct cp_plist *p) { (void)v;cp_plist_init(p);assert(cp_plist_add(p,-1,CP_P_DICT,NULL,0,0)==0);assert(cp_plist_put(p,0,"speechMode",CP_P_SINT,NULL,0,UINT64_MAX)>0);return 0; }
static int setup(void *v,struct cp_airplay *s,const struct cp_plist *request,struct cp_plist *p)
{ unsigned char key[32];int id=cp_plist_find(request,0,"streamConnectionID");struct context *c=v;++c->setups;assert(id>0 && request->nodes[id].kind==CP_P_UINT);assert(!cp_airplay_stream_key(s,request->nodes[id].integer,1,key));cp_plist_init(p);assert(cp_plist_add(p,-1,CP_P_DICT,NULL,0,0)==0);assert(cp_plist_put(p,0,"TEST_ONLY_stream_key",CP_P_DATA,key,32,0)>0);return 0; }
static int record(void *v) { ++((struct context *)v)->records;return 0; }
static void close_backend(void *v) { ++((struct context *)v)->closes; }
int main(int argc,char **argv)
{
    struct cp_airplay_config c;struct context ctx;struct cp_airplay *s;unsigned char head[4],*data;size_t n;FILE *f;int rc=0;unsigned i;
    if (argc==1) { units();transport_tests();return 0; }assert(argc==4);memset(&c,0,sizeof(c));memset(&ctx,0,sizeof(ctx));ctx.authorized=atoi(argv[3]);
    f=fopen(argv[2],"rb");assert(f && fread(ctx.public,1,32,f)==32);fclose(f);
    for (i=0;i<32;++i) c.seed[i]=(unsigned char)i;c.identifier=(const unsigned char *)"MMI3G-TEST-ACCESSORY";c.identifier_length=20;c.crypto_library=argv[1];c.store.context=&ctx;c.store.lookup=lookup;c.store.save=save;c.context=&ctx;c.send=send_packet;c.authorized=authorized;c.info=info;c.setup=setup;c.record=record;c.close=close_backend;c.identity.certificate=cert;c.identity.sign_digest=sign;
    s=cp_airplay_create(&c,1);assert(s);data=malloc(262144);assert(data);_setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
    while (fread(head,1,4,stdin)==4) { n=((unsigned)head[0]<<24)|((unsigned)head[1]<<16)|((unsigned)head[2]<<8)|head[3];assert(n && n<=262144 && fread(data,1,n,stdin)==n);if (cp_airplay_feed(s,data,n,2)) { rc=3;break; } }
    if (!rc && cp_airplay_eof(s)) rc=3;cp_airplay_destroy(s);assert(ctx.closes==1);fprintf(stderr,"closes=%d setups=%d records=%d TEST_ONLY=1\n",ctx.closes,ctx.setups,ctx.records);free(data);return rc;
}
