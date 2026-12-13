/* SPDX-License-Identifier: GPL-3.0-only. Bounded raw IPv6 TCP channel. */
#include "lwip_channel.h"
#include "lwip/tcp.h"
#include <stdlib.h>
#include <string.h>
#define CAPACITY 16384
struct mmi_lwip_channel {
 struct tcp_pcb *listener,*client;struct mmi_lwip_ops ops;ip6_addr_t peer;unsigned port;
 unsigned char rx[CAPACITY],tx[CAPACITY];size_t received,queued;
 int admitted,fin,eof,failed,stepping,closed;
};
static void client_error(void *v,err_t error){struct mmi_lwip_channel *c=v;(void)error;c->client=NULL;c->failed=1;}
static err_t input(void *v,struct tcp_pcb *p,struct pbuf *b,err_t error){
 struct mmi_lwip_channel *c=v;
 if(!b){c->fin=1;return ERR_OK;}
 if(error!=ERR_OK||p!=c->client||c->failed){pbuf_free(b);tcp_abort(p);c->client=NULL;c->failed=1;return ERR_ABRT;}
 if(b->tot_len>CAPACITY-c->received)return ERR_MEM;
 pbuf_copy_partial(b,c->rx+c->received,b->tot_len,0);c->received+=b->tot_len;pbuf_free(b);return ERR_OK;
}
static err_t accept_client(void *v,struct tcp_pcb *p,err_t error){
 struct mmi_lwip_channel *c=v;
 if(error!=ERR_OK||c->admitted||c->failed||!IP_IS_V6(&p->remote_ip)||!ip6_addr_cmp(ip_2_ip6(&p->remote_ip),&c->peer)){tcp_abort(p);return ERR_ABRT;}
 c->client=p;c->admitted=1;tcp_arg(p,c);tcp_err(p,client_error);tcp_recv(p,input);return ERR_OK;
}
struct mmi_lwip_channel *mmi_lwip_listen(struct netif *n,const ip6_addr_t *peer,unsigned port,const struct mmi_lwip_ops *ops){
 struct mmi_lwip_channel *c;struct tcp_pcb *p;ip_addr_t local;
 if(!n||!peer||!ops||!ops->data||port>65535||!netif_is_up(n)||!netif_is_link_up(n)||
    !ip6_addr_isvalid(netif_ip6_addr_state(n,0))||!ip6_addr_islinklocal(peer)||ip6_addr_isany(peer)||ip6_addr_ismulticast(peer))return NULL;
 c=calloc(1,sizeof *c);if(!c)return NULL;c->ops=*ops;c->peer=*peer;
 ip6_addr_assign_zone(&c->peer,IP6_UNICAST,n);ip_addr_copy_from_ip6(local,*netif_ip6_addr(n,0));
 p=tcp_new_ip_type(IPADDR_TYPE_V6);if(!p){free(c);return NULL;}tcp_bind_netif(p,n);
 if(tcp_bind(p,&local,(u16_t)port)!=ERR_OK){tcp_abort(p);free(c);return NULL;}
 c->port=p->local_port;c->listener=tcp_listen_with_backlog(p,1);
 if(!c->listener){tcp_abort(p);free(c);return NULL;}
 tcp_arg(c->listener,c);tcp_accept(c->listener,accept_client);return c;
}
unsigned mmi_lwip_port(const struct mmi_lwip_channel *c){return c&&!c->failed&&!c->closed?c->port:0;}
int mmi_lwip_send(struct mmi_lwip_channel *c,const unsigned char *p,size_t n){
 if(!c||c->failed||c->closed||(!p&&n))return -1;if(n>CAPACITY-c->queued)return 1;
 if(n)memcpy(c->tx+c->queued,p,n);c->queued+=n;return 0;
}
void mmi_lwip_abort(struct mmi_lwip_channel *c){if(c)c->failed=1;}
int mmi_lwip_step(struct mmi_lwip_channel *c){
 err_t e;int r=0;if(!c||c->stepping)return -1;if(c->failed)return -1;if(c->closed)return 1;c->stepping=1;
 if(c->client&&c->received){
  size_t n=c->received;if(n>4096)n=4096;r=c->ops.data(c->ops.context,c->rx,n);
  if(c->failed||r<0)goto fail;
  if(!r){tcp_recved(c->client,(u16_t)n);c->received-=n;memmove(c->rx,c->rx+n,c->received);}
 }
 if(c->client&&c->queued){
  size_t n=c->queued;if(n>tcp_sndbuf(c->client))n=tcp_sndbuf(c->client);
  if(n){e=tcp_write(c->client,c->tx,(u16_t)n,TCP_WRITE_FLAG_COPY);
   if(e==ERR_OK){c->queued-=n;memmove(c->tx,c->tx+n,c->queued);}else if(e!=ERR_MEM)goto fail;
  }
  e=tcp_output(c->client);if(e!=ERR_OK&&e!=ERR_MEM)goto fail;
 }
 if(c->fin&&!c->received&&!c->eof){c->eof=1;if(c->ops.eof)c->ops.eof(c->ops.context);if(c->failed)goto fail;}
 if(c->client&&c->eof&&!c->queued&&!c->client->unacked&&!c->client->unsent){
  /* Keep callbacks until close succeeds; ERR_MEM must preserve PCB ownership. */
  struct tcp_pcb *p=c->client;tcp_arg(p,NULL);tcp_err(p,NULL);tcp_recv(p,NULL);e=tcp_close(p);
  if(e==ERR_OK){c->client=NULL;c->closed=1;}else{tcp_arg(p,c);tcp_err(p,client_error);tcp_recv(p,input);if(e!=ERR_MEM)goto fail;}
 }
 c->stepping=0;return c->closed?1:0;
fail:c->failed=1;c->stepping=0;return -1;
}
void mmi_lwip_destroy(struct mmi_lwip_channel *c){
 if(!c)return;
 if(c->client){tcp_arg(c->client,NULL);tcp_err(c->client,NULL);tcp_recv(c->client,NULL);tcp_abort(c->client);}
 if(c->listener){tcp_arg(c->listener,NULL);tcp_accept(c->listener,NULL);tcp_close(c->listener);}
 memset(c,0,sizeof *c);free(c);
}
