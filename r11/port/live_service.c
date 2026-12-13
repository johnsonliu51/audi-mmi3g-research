/* SPDX-License-Identifier: GPL-3.0-only. Real IPv6 control/event/timing endpoints.
 * Wire timing reference: playport NtpClock.kt, commit 9a0882dd0ffe48e467b59d58b12d81391df55ade.
 * No test identity or simulated authorization is used here. */
#include "live_service.h"
#include "music.h"
#include "lwip_channel.h"
#include "cp_control_cipher.h"
#include "cp_rtsp.h"
#include "lwip/udp.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
struct mmi_live_service {
 struct mmi_music *music;
 struct netif *net;ip6_addr_t peer,local;struct mmi_receiver_session *receiver;
 struct mmi_lwip_channel *control,*event;struct udp_pcb *timing;
 struct cp_control_cipher *event_cipher;struct cp_rtsp *event_rtsp;
 uint64_t now,previous,last_timing,pending,offset;unsigned peer_timing;
 int closed,failed,initial;
};
static uint64_t get64(const unsigned char *p){unsigned i;uint64_t v=0;for(i=0;i<8;i++)v=(v<<8)|p[i];return v;}
static void put64(unsigned char *p,uint64_t v){unsigned i;for(i=0;i<8;i++){p[7-i]=(unsigned char)v;v>>=8;}}
static uint64_t timestamp(struct mmi_live_service *s){return ((s->now/1000)<<32)+((s->now%1000)<<32)/1000+s->offset;}
static int send_udp(struct mmi_live_service *s,const unsigned char *b){
 struct pbuf *p;ip_addr_t peer;err_t e;p=pbuf_alloc(PBUF_TRANSPORT,32,PBUF_RAM);if(!p)return -1;
 if(pbuf_take(p,b,32)!=ERR_OK){pbuf_free(p);return -1;}
 ip_addr_copy_from_ip6(peer,s->peer);e=udp_sendto_if(s->timing,p,&peer,(u16_t)s->peer_timing,s->net);pbuf_free(p);return e==ERR_OK?0:-1;
}
static void timing_received(void *v,struct udp_pcb *pcb,struct pbuf *p,const ip_addr_t *a,u16_t port){
 struct mmi_live_service *s=v;unsigned char b[32],r[32];uint64_t t1,t2,t3,t4,rtt;int64_t x,y;
 (void)pcb;if(!p)return;
 if(s->closed||p->tot_len!=32||!IP_IS_V6(a)||!ip6_addr_cmp(ip_2_ip6(a),&s->peer)||port!=s->peer_timing){pbuf_free(p);return;}
 pbuf_copy_partial(p,b,32,0);pbuf_free(p);if(b[0]!=0x80||b[2]||b[3]!=7)return;
 if(b[1]==210){memset(r,0,32);r[0]=0x80;r[1]=211;r[3]=7;memcpy(r+8,b+24,8);put64(r+16,timestamp(s));put64(r+24,timestamp(s));if(send_udp(s,r))s->failed=1;}
 else if(b[1]==211&&s->pending){
  t1=get64(b+8);if(t1!=s->pending)return;s->pending=0;t2=get64(b+16);t3=get64(b+24);t4=timestamp(s);
  rtt=(t4-t1)-(t3-t2);if(rtt>(UINT64_C(2)<<32))return;
  x=(int64_t)(t2-t1);y=(int64_t)(t3-t4);s->offset+=(uint64_t)(x/2+y/2+(x%2+y%2)/2);
 }
}
static int control_send(void *v,const unsigned char *p,size_t n){return mmi_lwip_send(((struct mmi_live_service *)v)->control,p,n)?-1:0;}
static int control_data(void *v,const unsigned char *p,size_t n){struct mmi_live_service *s=v;return s->closed?-1:mmi_receiver_control(s->receiver,p,n,s->now);}
static void control_eof(void *v){struct mmi_live_service *s=v;if(mmi_receiver_eof(s->receiver))s->failed=1;s->closed=1;}
static void closed(void *v){((struct mmi_live_service *)v)->closed=1;}
static int event_send(void *v,const unsigned char *p,size_t n){return mmi_lwip_send(((struct mmi_live_service *)v)->event,p,n)?-1:0;}
static int event_plain(void *v,const unsigned char *p,size_t n){return cp_rtsp_feed(((struct mmi_live_service *)v)->event_rtsp,p,n);}
static int event_data(void *v,const unsigned char *p,size_t n){return cp_control_cipher_feed(((struct mmi_live_service *)v)->event_cipher,p,n);}
static void event_eof(void *v){struct mmi_live_service *s=v;s->failed=1;}
static int event_request(void *v,const struct cp_rtsp_request *r){
 struct mmi_live_service *s=v;unsigned char out[512];size_t n;
 /* No unsolicited input events. Acknowledge incoming event messages only. */
 if(cp_rtsp_response(r,200,NULL,NULL,0,out,sizeof out,&n))return -1;
 return cp_control_cipher_send(s->event_cipher,out,n);
}
static int put_string(struct cp_plist *p,int parent,const char *key,const char *value){return cp_plist_put(p,parent,key,CP_P_STRING,value,strlen(value),0);}
static int info(void *v,struct cp_plist *p){
 struct mmi_live_service *s=v;int a,d;char mac[18];
 snprintf(mac,sizeof mac,"%02X:%02X:%02X:%02X:%02X:%02X",s->net->hwaddr[0],s->net->hwaddr[1],s->net->hwaddr[2],s->net->hwaddr[3],s->net->hwaddr[4],s->net->hwaddr[5]);
 if(cp_plist_add(p,-1,CP_P_DICT,NULL,0,0)!=0)return -1;
 if(put_string(p,0,"name","MMI3G Experimental")<0||put_string(p,0,"model","MMI3G")<0||put_string(p,0,"manufacturer","Local Development")<0||
    put_string(p,0,"sourceVersion","366.0")<0||put_string(p,0,"deviceID",mac)<0||
    cp_plist_put(p,0,"features",CP_P_UINT,NULL,0,UINT64_C(0x615653aee2))<0||
    cp_plist_put(p,0,"statusFlags",CP_P_UINT,NULL,0,4)<0||cp_plist_put(p,0,"keepAliveLowPower",CP_P_BOOL,NULL,0,0)<0)return -1;
 if(cp_plist_key(p,0,"displays")<0||(a=cp_plist_add(p,0,CP_P_ARRAY,NULL,0,0))<0||(d=cp_plist_add(p,a,CP_P_DICT,NULL,0,0))<0)return -1;
 if(put_string(p,d,"uuid","b7e6c5a0-1111-4000-8000-000000000001")<0||
    cp_plist_put(p,d,"type",CP_P_UINT,NULL,0,110)<0||
    cp_plist_put(p,d,"widthPixels",CP_P_UINT,NULL,0,720)<0||cp_plist_put(p,d,"heightPixels",CP_P_UINT,NULL,0,432)<0||
    cp_plist_put(p,d,"maxFPS",CP_P_UINT,NULL,0,15)<0||cp_plist_put(p,d,"features",CP_P_UINT,NULL,0,0)<0||
    cp_plist_put(p,d,"primaryInputDevice",CP_P_UINT,NULL,0,0)<0)return -1;
 if(mmi_music_formats(p))return -1;
 if(cp_plist_key(p,0,"hidDevices")<0||cp_plist_add(p,0,CP_P_ARRAY,NULL,0,0)<0)return -1;
 return 0;
}
static int initial_setup(void *v,struct cp_airplay *control,const struct cp_plist *request,struct cp_plist *response){
 struct mmi_live_service *s=v;struct mmi_lwip_ops ops;unsigned char read[32],write[32];ip_addr_t local;int node;
 if(s->initial||s->closed||cp_airplay_event_keys(control,read,write))return -1;
 node=cp_plist_find(request,0,"timingPort");
 if(node<0||request->nodes[node].kind!=CP_P_UINT||!request->nodes[node].integer||request->nodes[node].integer>65535)goto bad;
 s->peer_timing=(unsigned)request->nodes[node].integer;
 s->event_rtsp=cp_rtsp_create(event_request,s);s->event_cipher=cp_control_cipher_create(read,write,event_plain,event_send,s);
 memset(read,0,32);memset(write,0,32);if(!s->event_rtsp||!s->event_cipher)goto bad;
 memset(&ops,0,sizeof ops);ops.context=s;ops.data=event_data;ops.eof=event_eof;
 s->event=mmi_lwip_listen(s->net,&s->peer,0,&ops);if(!s->event)goto bad;
 s->timing=udp_new_ip_type(IPADDR_TYPE_V6);if(!s->timing)goto bad;
 ip_addr_copy_from_ip6(local,s->local);udp_bind_netif(s->timing,s->net);
 if(udp_bind(s->timing,&local,0)!=ERR_OK||!s->timing->local_port)goto bad;
 udp_recv(s->timing,timing_received,s);
 if(cp_plist_add(response,-1,CP_P_DICT,NULL,0,0)!=0||cp_plist_put(response,0,"eventPort",CP_P_UINT,NULL,0,mmi_lwip_port(s->event))<0||
    cp_plist_put(response,0,"timingPort",CP_P_UINT,NULL,0,s->timing->local_port)<0||cp_plist_key(response,0,"enabledFeatures")<0||cp_plist_add(response,0,CP_P_ARRAY,NULL,0,0)<0)goto bad;
 s->initial=1;printf("stage=initial_setup event_port=%u timing_port=%u\n",mmi_lwip_port(s->event),s->timing->local_port);return 0;
bad:memset(read,0,32);memset(write,0,32);s->failed=1;return -1;
}
struct mmi_live_service *mmi_live_service_create(struct netif *net,const ip6_addr_t *peer,struct cp_wired *wired,
 const struct cp_airplay_config *c,const struct mmi_video_output *output,uint64_t now){
 struct mmi_live_service *s;struct cp_airplay_config config;struct mmi_lwip_ops ops;char local_text[48],peer_text[48];
 if(!net||!peer||!wired||!c||!output)return NULL;s=calloc(1,sizeof *s);if(!s)return NULL;
 s->net=net;s->peer=*peer;s->local=*netif_ip6_addr(net,0);s->now=s->previous=now;ip6_addr_assign_zone(&s->peer,IP6_UNICAST,net);
 memset(&ops,0,sizeof ops);ops.context=s;ops.data=control_data;ops.eof=control_eof;s->control=mmi_lwip_listen(net,peer,0,&ops);if(!s->control)goto bad;
 ip6addr_ntoa_r(&s->local,local_text,sizeof local_text);ip6addr_ntoa_r(&s->peer,peer_text,sizeof peer_text);
 config=*c;config.context=s;config.send=control_send;config.info=info;config.setup=initial_setup;config.close=closed;
 s->receiver=mmi_receiver_create(&config,wired,output,local_text,peer_text,now);if(!s->receiver)goto bad;
 s->music=mmi_music_create(net,peer);
 if(!s->music)goto bad;
 mmi_receiver_music(s->receiver,s->music);
 return s;
bad:mmi_live_service_destroy(s);return NULL;
}
unsigned mmi_live_service_port(const struct mmi_live_service *s){return s?mmi_lwip_port(s->control):0;}
int mmi_live_service_step(struct mmi_live_service *s,uint64_t now){
 int r;unsigned char b[32];if(!s||s->failed||now<s->previous)return -1;if(s->closed)return 1;s->now=s->previous=now;
 r=mmi_lwip_step(s->control);if(r<0){fprintf(stderr,"receiver_component_failure=control_channel\n");return -1;}if(s->closed)return s->failed?-1:1;
 if(s->event&&mmi_lwip_step(s->event)){fprintf(stderr,"receiver_component_failure=event_channel\n");return -1;}
 if(s->initial&&now-s->last_timing>=1000){memset(b,0,32);b[0]=0x80;b[1]=210;b[3]=7;s->pending=timestamp(s);put64(b+24,s->pending);s->last_timing=now;if(send_udp(s,b))return -1;}
 mmi_music_step(s->music);
 r=mmi_receiver_step(s->receiver,now);if(r<0)fprintf(stderr,"receiver_component_failure=control_or_video_stream\n");if(s->failed)return -1;return r;
}
uint64_t mmi_live_service_frames(const struct mmi_live_service *s){return s?mmi_receiver_frames(s->receiver):0;}
void mmi_live_service_destroy(struct mmi_live_service *s){
 if(!s)return;s->closed=1;mmi_lwip_destroy(s->control);mmi_lwip_destroy(s->event);if(s->timing)udp_remove(s->timing);
 cp_control_cipher_destroy(s->event_cipher);cp_rtsp_destroy(s->event_rtsp);mmi_receiver_destroy(s->receiver);mmi_music_destroy(s->music);memset(s,0,sizeof *s);free(s);
}
