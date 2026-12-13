/* SPDX-License-Identifier: GPL-3.0-only. K0742 entertainment PCM only. */
#define _QNX_SOURCE 1
#include <sys/ioctl.h>
#include <sys/asoundlib.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "pcm_output.h"
#include "music.h"
#include "oem_player.h"

struct pcm_output {
    void *library;
    snd_pcm_t *device;
    int (*open)(snd_pcm_t **,int,int,int);
    int (*params)(snd_pcm_t *,snd_pcm_channel_params_t *);
    int (*setup)(snd_pcm_t *,snd_pcm_channel_setup_t *);
    int (*prepare)(snd_pcm_t *,int);
    ssize_t (*write)(snd_pcm_t *,const void *,size_t);
    int (*flush)(snd_pcm_t *,int);
    int (*close)(snd_pcm_t *);
    int ready;
    unsigned rate,position,read_bytes;
    uint64_t progress;
    struct player *audio;
    struct pcm_output *fallback;
};

void pcm_close_media(struct pcm_output *o)
{
    if (!o) return;
    if(o->audio)player_stop(o->audio);
    if(o->fallback)pcm_close_media(o->fallback);
    if (o->device) {
        if (o->ready) o->flush(o->device,SND_PCM_CHANNEL_PLAYBACK);
        o->close(o->device);
    }
    if (o->library) dlclose(o->library);
    free(o);
}

static struct pcm_output *direct_open(unsigned rate,unsigned *fragment)
{
    snd_pcm_channel_params_t p;
    snd_pcm_channel_setup_t actual;
    struct pcm_output *o=calloc(1,sizeof *o);
    const char *stage="library";
    int rc=-1;
    if (!o) return NULL;
    o->library=dlopen("/usr/lib/libasound.so.2",RTLD_NOW|RTLD_LOCAL);
    if (!o->library) goto failed;
#define BIND(member,name) do { \
    void *fn=dlsym(o->library,name); stage=name; \
    if (!fn || sizeof fn!=sizeof o->member) goto failed; \
    memcpy(&o->member,&fn,sizeof fn); \
} while(0)
    BIND(open,"snd_pcm_open");
    BIND(params,"snd_pcm_plugin_params");
    BIND(setup,"snd_pcm_plugin_setup");
    BIND(prepare,"snd_pcm_plugin_prepare");
    BIND(write,"snd_pcm_plugin_write");
    BIND(flush,"snd_pcm_plugin_flush");
    BIND(close,"snd_pcm_close");
#undef BIND
    stage="open";
    rc=o->open(&o->device,0,0,SND_PCM_OPEN_PLAYBACK|SND_PCM_OPEN_NONBLOCK);
    if (rc<0) { o->device=NULL; goto failed; }
    memset(&p,0,sizeof p);
    p.channel=SND_PCM_CHANNEL_PLAYBACK;
    p.mode=SND_PCM_MODE_BLOCK;
    p.start_mode=SND_PCM_START_DATA;
    p.stop_mode=SND_PCM_STOP_STOP;
    p.format.format=SND_PCM_SFMT_S16_LE;
    p.format.rate=rate;
    p.format.voices=2;
    p.format.interleave=1;
    p.buf.block.frag_size=1024;
    p.buf.block.frags_min=1;
    p.buf.block.frags_max=4;
    stage="params";
    rc=o->params(o->device,&p);
    if (rc<0) goto failed;
    memset(&actual,0,sizeof actual);
    actual.channel=p.channel;
    stage="setup";
    rc=o->setup(o->device,&actual);
    if (rc<0 || actual.buf.block.frag_size<4 || actual.buf.block.frag_size>8192 ||
        actual.buf.block.frag_size%4 || actual.format.voices!=2 || actual.format.rate!=(int)rate ||
        actual.format.format!=SND_PCM_SFMT_S16_LE || !actual.format.interleave) goto failed;
    stage="prepare";
    rc=o->prepare(o->device,p.channel);
    if (rc<0) goto failed;
    o->ready=1;
    *fragment=(unsigned)actual.buf.block.frag_size;
    printf("av_pcm=ready card=0 device=0 rate=%u fragment=%u\n",rate,*fragment);
    return o;
failed:
    printf("av_pcm=failed stage=%s rc=%d rate=%u\n",stage,rc,rate);
    pcm_close_media(o);
    return NULL;
}

struct pcm_output *pcm_open_media(unsigned rate,unsigned *fragment){
 struct pcm_output *o;
 if(rate!=48000&&rate!=44100)return NULL;
 o=calloc(1,sizeof *o);
 if(!o)return NULL;
 o->audio=player_audio_start(rate,0);
 if(!o->audio){free(o);return direct_open(rate,fragment);}
 o->rate=rate;*fragment=1024;o->progress=player_clock();
 printf("wired_music=route_try output=TDM1_20_SAD rate=%u\n",rate);
 return o;
}

int pcm_write_media(struct pcm_output *o,const void *data,size_t n)
{
    ssize_t rc;
    if(o->audio){
        unsigned ms,read_bytes,frag;
        uint64_t now=player_clock();
        int dead=player_status(o->audio,&ms,&read_bytes);
        if(ms>o->position&&read_bytes>0){
            if(!o->position)printf("wired_music=mixer_progress ms=%u bytes=%u\n",ms,read_bytes);
            o->position=ms;o->progress=now;
        }
        if(read_bytes>o->read_bytes&&!o->read_bytes)puts("wired_music=mixer_read");
        o->read_bytes=read_bytes;
        if(!dead&&now>=o->progress&&now-o->progress<2500)
            return player_audio_write(o->audio,data,n);
        printf("wired_music=mixer_fallback dead=%d bytes=%u ms=%u\n",dead,read_bytes,ms);
        player_stop(o->audio);o->audio=NULL;
        o->fallback=direct_open(o->rate,&frag);
        if(!o->fallback)return -1;
    }
    if(o->fallback)return pcm_write_media(o->fallback,data,n);
    errno=0;
    rc=o->write(o->device,data,n);
    if (rc>=0) return (int)rc;
    if (rc==-EAGAIN || errno==EAGAIN || errno==EINTR) return 0;
    if (rc==-EPIPE || errno==EPIPE) {
        if (o->prepare(o->device,SND_PCM_CHANNEL_PLAYBACK)>=0) return 0;
    }
    printf("av_pcm_write_error=%ld errno=%d\n",(long)rc,errno);
    return -1;
}

/* Short, quiet 500 Hz tone, with 10 ms fades. Runs in a separate process. */
static int direct_tone(void)
{
    unsigned fragment=0,at=0,sent=0,i,tries;
    struct pcm_output *o=direct_open(48000,&fragment);
    short block[4096];
    struct timespec pause={0,2000000L};
    int rc=1;
    if (!o) return 2;
    for (tries=0; tries<800 && at<24000; ++tries) {
        if (!sent) {
            for (i=0;i<fragment/4;++i) {
                int t=(int)(at+i),phase=t%96;
                int gain=t<480?t:(t<23520?480:(t<24000?24000-t:0));
                int level=(phase<48?phase-24:72-phase)*40*gain/480;
                block[i*2]=block[i*2+1]=(short)level;
            }
        }
        rc=pcm_write_media(o,(unsigned char *)block+sent,fragment-sent);
        if (rc<0 || (unsigned)rc>fragment-sent) break;
        sent+=(unsigned)rc;
        if (sent==fragment) { at+=fragment/4; sent=0; }
        else nanosleep(&pause,NULL);
    }
    pause.tv_nsec=180000000L;
    nanosleep(&pause,NULL);
    pcm_close_media(o);
    printf("speaker_check=local frames_submitted=%u audible=observe\n",at);
    return at>=24000?0:3;
}

int mmi_speaker_check(void){
 struct player *a=player_audio_start(48000,1);
 unsigned ms=0,read_bytes=0,i;
 struct timespec tick={0,20000000L};
 int ok=0;
 if(a){
  for(i=0;i<200;i++){
   int done=player_status(a,&ms,&read_bytes);
   if(read_bytes>=288000&&ms>=1250){ok=1;break;}
   if(done)break;
   nanosleep(&tick,NULL);
  }
  printf("speaker_check=mixer output=TDM1_20_SAD bytes=%u position_ms=%u progress=%d audible=observe\\n",read_bytes,ms,ok);
  player_stop(a);
  if(ok)return 0;
 }
 puts("speaker_check=mixer_unconfirmed fallback=direct_pcm");
 return direct_tone();
}
