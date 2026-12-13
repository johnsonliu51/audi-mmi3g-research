/* SPDX-License-Identifier: GPL-3.0-only. IPv6 video backend for receiver_session.
 * Same video_tcp ABI, using the phone's owned lwIP interface instead of sockets.
 */
#include "video_tcp.h"
#include "lwip_channel.h"
#include <stdlib.h>
#include <string.h>
struct mmi_video_tcp {
 struct mmi_video_session *session;struct netif *net;ip6_addr_t local,peer;
 struct mmi_lwip_channel *channel;uint64_t previous,last,now;
 unsigned port;int attempted,recording,closed,result,in_step,finish;
};
void mmi_video_tcp_close(struct mmi_video_tcp *e){
 if(!e||e->closed)return;e->closed=1;e->port=0;
 if(e->channel)mmi_lwip_abort(e->channel);
 mmi_video_abort(e->session);
 /* Never free a channel from inside its protocol callback. */
 if(!e->in_step){mmi_lwip_destroy(e->channel);e->channel=NULL;}
}
static int fail(struct mmi_video_tcp *e){if(e){e->result=-1;mmi_video_tcp_close(e);}return -1;}
static int data(void *v,const unsigned char *p,size_t n){
 struct mmi_video_tcp *e=v;
 if(e->closed)return -1;
 if(!e->recording)return 1;
 if(mmi_video_feed(e->session,p,n)){e->result=-1;return -1;}
 e->last=e->now;return 0;
}
static void eof(void *v){
 struct mmi_video_tcp *e=v;
 if(!e->recording||mmi_video_eof(e->session)||!mmi_video_frames(e->session))e->result=-1;
 else e->result=1;e->finish=1;
}
struct mmi_video_tcp *mmi_video_tcp_create(struct mmi_video_session *s,const char *local,const char *peer){
 struct mmi_video_tcp *e;struct netif *n,*found=NULL;ip6_addr_t a,b;unsigned count=0;
 if(!s||!local||!peer||strchr(local,'%')||strchr(peer,'%')||!ip6addr_aton(local,&a)||!ip6addr_aton(peer,&b)||
    !ip6_addr_islinklocal(&a)||!ip6_addr_islinklocal(&b)||ip6_addr_cmp_zoneless(&a,&b))return NULL;
 NETIF_FOREACH(n){
  if(netif_is_up(n)&&netif_is_link_up(n)&&ip6_addr_isvalid(netif_ip6_addr_state(n,0))&&ip6_addr_cmp_zoneless(&a,netif_ip6_addr(n,0))){found=n;count++;}
 }
 if(count!=1)return NULL;e=calloc(1,sizeof *e);if(!e)return NULL;
 e->session=s;e->net=found;e->local=a;e->peer=b;return e;
}
unsigned mmi_video_tcp_setup(struct mmi_video_tcp *e,uint64_t id,uint64_t now){
 struct mmi_lwip_ops ops;
 if(!e||e->closed)return 0;if(e->attempted){fail(e);return 0;}e->attempted=1;e->last=e->previous=e->now=now;
 if(mmi_video_start(e->session,id)){fail(e);return 0;}
 memset(&ops,0,sizeof ops);ops.context=e;ops.data=data;ops.eof=eof;
 e->channel=mmi_lwip_listen(e->net,&e->peer,0,&ops);
 if(!e->channel){fail(e);return 0;}e->port=mmi_lwip_port(e->channel);if(!e->port)fail(e);return e->port;
}
int mmi_video_tcp_record(struct mmi_video_tcp *e){
 if(!e||e->closed||!e->port)return -1;if(e->recording)return 0;
 if(mmi_video_record(e->session))return fail(e);e->recording=1;return 0;
}
int mmi_video_tcp_step(struct mmi_video_tcp *e,uint64_t now){
 int r;if(!e)return -1;if(e->closed)return e->result?e->result:-1;
 if(!e->port||now<e->previous||now-e->last>=10000||!netif_is_up(e->net)||!netif_is_link_up(e->net)||
    !ip6_addr_isvalid(netif_ip6_addr_state(e->net,0))||!ip6_addr_cmp_zoneless(&e->local,netif_ip6_addr(e->net,0)))return fail(e);
 e->now=e->previous=now;e->in_step=1;r=mmi_lwip_step(e->channel);e->in_step=0;
 if(!e->closed&&!e->finish&&e->recording&&mmi_video_tick(e->session))return fail(e);
 if(r<0||e->result<0)return fail(e);
 if(e->closed||e->finish){mmi_lwip_destroy(e->channel);e->channel=NULL;mmi_video_tcp_close(e);return e->result?e->result:-1;}
 return 0;
}
void mmi_video_tcp_destroy(struct mmi_video_tcp *e){if(e){mmi_video_tcp_close(e);mmi_lwip_destroy(e->channel);free(e);}}
