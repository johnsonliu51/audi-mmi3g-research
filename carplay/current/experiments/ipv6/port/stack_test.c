/* Offline Ethernet test adapter. No USB, sockets, certificate or production entropy. */
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#include "lwip/init.h"
#include "lwip/netif.h"
#include "lwip/timeouts.h"
#include "lwip/tcp.h"
#include "lwip/ethip6.h"
#include "netif/ethernet.h"
static u32_t now;
u32_t sys_now(void) { return now; }
static err_t emit(struct netif *n, struct pbuf *p) {
 unsigned char b[1600],h[2]; (void)n;
 if(p->tot_len>sizeof b) return ERR_BUF;
 pbuf_copy_partial(p,b,p->tot_len,0); h[0]=(unsigned char)(p->tot_len>>8); h[1]=(unsigned char)p->tot_len;
 if(fwrite(h,1,2,stdout)!=2 || fwrite(b,1,p->tot_len,stdout)!=p->tot_len) return ERR_IF;
 return ERR_OK;
}
static err_t initif(struct netif *n) {
 static const unsigned char mac[6]={2,0,0,0,0,1};
 n->name[0]='c'; n->name[1]='p'; n->hwaddr_len=6; memcpy(n->hwaddr,mac,6);
 n->mtu=1500; n->flags=NETIF_FLAG_ETHERNET|NETIF_FLAG_BROADCAST;
 n->linkoutput=emit; n->output_ip6=ethip6_output; return ERR_OK;
}
static err_t received(void *a,struct tcp_pcb *pcb,struct pbuf *p,err_t e) {
 unsigned char b[1500]; err_t w; (void)a;
 if(!p) return tcp_close(pcb);
 if(e!=ERR_OK || p->tot_len>sizeof b) { pbuf_free(p); tcp_abort(pcb); return ERR_ABRT; }
 pbuf_copy_partial(p,b,p->tot_len,0);
 w=tcp_write(pcb,b,p->tot_len,TCP_WRITE_FLAG_COPY);
 if(w!=ERR_OK) return w; /* lwIP retains p and retries on ERR_MEM. */
 tcp_recved(pcb,p->tot_len); pbuf_free(p); tcp_output(pcb); return ERR_OK;
}
static err_t accepted(void *a,struct tcp_pcb *p,err_t e) {
 (void)a; if(e!=ERR_OK) return e; tcp_recv(p,received); return ERR_OK;
}
int main(void) {
 struct netif n; struct tcp_pcb *p,*listener; unsigned char h[2],b[1600]; unsigned len; struct pbuf *q;
#ifdef _WIN32
 _setmode(_fileno(stdin),_O_BINARY); _setmode(_fileno(stdout),_O_BINARY);
#endif
 lwip_init(); memset(&n,0,sizeof n);
 if(!netif_add_noaddr(&n,0,initif,ethernet_input)) return 2;
 netif_set_default(&n); netif_create_ip6_linklocal_address(&n,1);
 netif_set_link_up(&n); netif_set_up(&n);
 p=tcp_new_ip_type(IPADDR_TYPE_V6); if(!p || tcp_bind(p,IP6_ADDR_ANY,7000)!=ERR_OK) return 3;
 listener=tcp_listen(p); if(!listener) return 4; tcp_accept(listener,accepted);
 while(fread(h,1,2,stdin)==2) {
  len=((unsigned)h[0]<<8)|h[1];
  if(len==0) { now+=100; sys_check_timeouts(); }
  else { if(len>sizeof b || fread(b,1,len,stdin)!=len) return 5;
   q=pbuf_alloc(PBUF_RAW,(u16_t)len,PBUF_POOL); if(!q) return 6;
   if(pbuf_take(q,b,(u16_t)len)!=ERR_OK) { pbuf_free(q); return 7; }
   if(n.input(q,&n)!=ERR_OK) pbuf_free(q);
  }
  /* A zero-size frame is an output batch delimiter, never an Ethernet frame. */
  h[0]=h[1]=0; if(fwrite(h,1,2,stdout)!=2 || fflush(stdout)!=0) return 8;
 }
 return ferror(stdin)?9:0;
}
