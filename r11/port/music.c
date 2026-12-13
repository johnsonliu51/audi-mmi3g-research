/* SPDX-License-Identifier: GPL-3.0-only. Wired stereo LPCM, no microphone.
 * Interoperability reference: nbt-android-auto src/carplay/cp_audio.c and
 * cp_airplay.c (RTP framing and format bits). */
#include "music.h"
#include "pcm_output.h"
#include "lwip/udp.h"
#include "monocypher.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

struct mmi_music {
    struct netif *net;
    ip6_addr_t peer;
    struct udp_pcb *data,*control;
    struct cp_airplay *session;
    struct pcm_output *pcm;
    uint64_t id;
    unsigned char key[32],packet[4096],samples[4096],queue[32768];
    unsigned fragment,offset,queued,remaining,received,dropped,written;
    unsigned last,rate,failed;
};

int mmi_music_formats(struct cp_plist *p)
{
    const char *types[]={"media","compatibility","default"};
    int a,d,i,j;
    for (j=0;j<2;j++) {
        if (cp_plist_key(p,0,j?"audioLatencies":"audioFormats")<0) return -1;
        a=cp_plist_add(p,0,CP_P_ARRAY,NULL,0,0);
        if (a<0) return -1;
        for (i=0;i<3;i++) {
            d=cp_plist_add(p,a,CP_P_DICT,NULL,0,0);
            if (d<0 || cp_plist_put(p,d,"type",CP_P_UINT,NULL,0,100)<0 ||
                cp_plist_put(p,d,"audioType",CP_P_STRING,types[i],strlen(types[i]),0)<0 ||
                cp_plist_put(p,d,j?"outputLatencyMicros":"audioOutputFormats",
                             CP_P_UINT,NULL,0,j?0:0x8800)<0) return -1;
            if (j && cp_plist_put(p,d,"inputLatencyMicros",CP_P_UINT,NULL,0,0)<0) return -1;
        }
    }
    return 0;
}

struct mmi_music *mmi_music_create(struct netif *net,const ip6_addr_t *peer)
{
    struct mmi_music *m=calloc(1,sizeof *m);
    if (m) { m->net=net; m->peer=*peer; }
    return m;
}

static int receive_pcm(struct mmi_music *m,const unsigned char *p,unsigned n)
{
    unsigned seq,i,tail;
    unsigned char nonce[12]={0};
    crypto_aead_ctx cipher;
    int rc;
    if (n<=36 || n>sizeof m->packet || (n-36)%4 || p[0]!=0x80) return -1;
    seq=((unsigned)p[2]<<8)|p[3];
    if (m->received && ((seq-m->last-1)&65535u)>=32768u) return -1;
    memcpy(nonce+4,p+n-8,8);
    crypto_aead_init_ietf(&cipher,m->key,nonce);
    rc=crypto_aead_read(&cipher,m->samples,p+n-24,p+4,8,p+12,n-36);
    crypto_wipe(&cipher,sizeof cipher);
    if (rc) return -1;
    m->last=seq;
    if (!m->received++) printf("wired_music=first_valid_rtp rate=%u\n",m->rate);
    n-=36;
    if (n>sizeof m->queue-m->queued) return -1;
    if (m->offset+m->queued+n>sizeof m->queue) {
        memmove(m->queue,m->queue+m->offset,m->queued);
        m->offset=0;
    }
    tail=m->offset+m->queued;
    for (i=0;i<n;i+=2) {
        m->queue[tail+i]=m->samples[i+1];
        m->queue[tail+i+1]=m->samples[i];
    }
    m->queued+=n;
    return 0;
}

static void datagram(void *v,struct udp_pcb *pcb,struct pbuf *p,const ip_addr_t *addr,u16_t port)
{
    struct mmi_music *m=v;
    (void)port;
    if (!p) return;
    if (m->data==pcb && !m->failed && IP_IS_V6(addr) && ip6_addr_cmp(ip_2_ip6(addr),&m->peer) &&
        cp_airplay_playing(m->session)) {
        if (p->tot_len>sizeof m->packet ||
            pbuf_copy_partial(p,m->packet,p->tot_len,0)!=p->tot_len ||
            receive_pcm(m,m->packet,p->tot_len)) m->dropped++;
    }
    pbuf_free(p);
}

static struct udp_pcb *listen_music(struct mmi_music *m)
{
    struct udp_pcb *pcb=udp_new_ip_type(IPADDR_TYPE_V6);
    ip_addr_t local;
    if (!pcb) return NULL;
    ip_addr_copy_from_ip6(local,*netif_ip6_addr(m->net,0));
    udp_bind_netif(pcb,m->net);
    if (udp_bind(pcb,&local,0)!=ERR_OK || !pcb->local_port) {
        udp_remove(pcb);
        return NULL;
    }
    udp_recv(pcb,datagram,m);
    return pcb;
}

void mmi_music_stop(struct mmi_music *m)
{
    if (!m) return;
    if (m->data) {
        printf("wired_music=stop valid=%u dropped=%u submitted_bytes=%u\n",
               m->received,m->dropped,m->written);
        udp_remove(m->data);
    }
    if (m->control) udp_remove(m->control);
    pcm_close_media(m->pcm);
    crypto_wipe(&m->data,sizeof *m - offsetof(struct mmi_music,data));
}

void mmi_music_destroy(struct mmi_music *m)
{
    mmi_music_stop(m);
    free(m);
}

int mmi_music_setup(struct mmi_music *m,struct cp_airplay *session,const struct cp_plist *p,
                    int stream,struct cp_plist *reply,int array)
{
    int id=cp_plist_find(p,stream,"streamConnectionID");
    int fmt=cp_plist_find(p,stream,"audioFormat");
    int item;
    uint64_t format;
    if (!m || id<0 || fmt<0 || p->nodes[id].kind!=CP_P_UINT || p->nodes[fmt].kind!=CP_P_UINT) return 1;
    format=p->nodes[fmt].integer;
    if (format!=0x800 && format!=0x8000) {
        printf("wired_music=unsupported format=%lu\n",(unsigned long)format);
        return 1;
    }
    if (m->data && (m->id!=p->nodes[id].integer || m->rate!=(format==0x800?44100u:48000u)))
        mmi_music_stop(m);
    if (!m->data) {
        m->session=session;
        m->rate=format==0x800?44100:48000;
        m->id=p->nodes[id].integer;
        if (cp_airplay_stream_key(session,m->id,1,m->key)) goto unavailable;
        m->data=listen_music(m);
        m->control=listen_music(m);
        if (!m->data || !m->control) goto unavailable;
    }
    item=cp_plist_add(reply,array,CP_P_DICT,NULL,0,0);
    if (item<0 || cp_plist_put(reply,item,"type",CP_P_UINT,NULL,0,100)<0 ||
        cp_plist_put(reply,item,"streamConnectionID",CP_P_UINT,NULL,0,m->id)<0 ||
        cp_plist_put(reply,item,"dataPort",CP_P_UINT,NULL,0,m->data->local_port)<0 ||
        cp_plist_put(reply,item,"controlPort",CP_P_UINT,NULL,0,m->control->local_port)<0) return -1;
    printf("wired_music=bound rate=%u data=%u control=%u\n",m->rate,m->data->local_port,m->control->local_port);
    return 0;
unavailable:
    mmi_music_stop(m);
    puts("wired_music=unavailable");
    return 1;
}

void mmi_music_step(struct mmi_music *m)
{
    unsigned i;
    int rc;
    if (!m || !m->data || m->failed) return;
    if (!cp_airplay_playing(m->session)) {
        if(m->pcm){pcm_close_media(m->pcm);m->pcm=NULL;}
        m->offset=m->queued=m->remaining=0;
        return;
    }
    if(!m->queued)return;
    if (!m->pcm) {
        m->pcm=pcm_open_media(m->rate,&m->fragment);
        if (!m->pcm) { m->failed=1; return; }
    }
    for (i=0;i<4;i++) {
        if (!m->remaining) {
            if (m->queued<m->fragment) break;
            m->remaining=m->fragment;
        }
        rc=pcm_write_media(m->pcm,m->queue+m->offset,m->remaining);
        if (!rc) break;
        if (rc<0 || (unsigned)rc>m->remaining) {
            pcm_close_media(m->pcm);
            m->pcm=NULL;
            m->failed=1;
            break;
        }
        if (!m->written) puts("wired_music=first_pcm_write");
        m->written+=rc;
        m->offset+=rc;
        m->queued-=rc;
        m->remaining-=rc;
    }
}
