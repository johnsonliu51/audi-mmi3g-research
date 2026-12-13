/* SPDX-License-Identifier: GPL-3.0-only */
#include "video_route.h"
#include "movie.h"
#include "oem_player.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define CACHE (2u*1024*1024)
struct route{
 struct cp_screen_decoder sw;
 void *context;int (*release)(void *);
 struct player *hw;
 int attempted,eligible,silent,vcap,waiting;
 unsigned width,height,position,slots,retained;
 uint64_t start,read_at,time_at,show_at,checked;
 unsigned char cfg[2048],*cache;size_t cn,used;
 mmi_avc_config info;
};
void route_size(struct route *r,unsigned w,unsigned h){if(r){r->width=w;r->height=h;}}
int route_silent(struct route *r){return r&&r->silent;}
static void stop(struct route *r){
 if(r->vcap)mmi_vcap_close();
 r->vcap=0;
 if(r->hw)player_stop(r->hw);
 r->hw=NULL;
}
static void forget(struct route *r){
 if(r->cache){memset(r->cache,0,CACHE);free(r->cache);r->cache=NULL;}r->used=0;
}
void route_free(struct route *r){if(r){stop(r);forget(r);free(r);}}
static int fallback(struct route *r,const char *reason){
 size_t off=0;int rc;
 fprintf(stderr,"video_fallback=h264bsd reason=%s position_ms=%u slots=%u cached=%u\n",
         reason,r->position,r->slots,(unsigned)r->used);
 stop(r);
 rc=r->sw.configure(r->sw.context,&r->info,r->cfg,r->cn);
 r->waiting=!r->used;
 while(!rc&&off<r->used){
  unsigned n;memcpy(&n,r->cache+off,4);off+=4;
  r->silent=off+n<r->used;
  rc=r->sw.frame(r->sw.context,r->cache+off,n,0);off+=n;
 }
 r->silent=0;forget(r);return rc;
}
int route_running(struct route *r){return r&&r->hw;}
int route_poll(struct route *r){
 uint64_t t;unsigned ms,slots;
 if(!r||!r->hw)return 0;
 t=player_clock();
 if(!t||t<r->start)return fallback(r,"clock");
 if(player_status(r->hw,&ms,&slots))return fallback(r,"worker");
 if(slots>r->slots){r->slots=slots;r->read_at=t;}
 if(ms>r->position){r->position=ms;r->time_at=t;}
 if(t-r->time_at>2500||t-r->read_at>2500)return fallback(r,"stalled");
 if(!r->vcap&&slots>=3&&ms>=250){
  fprintf(stderr,"oem_video=progress slots=%u position_ms=%u\n",slots,ms);
  if(r->release(r->context))return fallback(r,"release");
  if(mmi_vcap_open())return fallback(r,"layer");
  r->vcap=1;r->show_at=player_clock();r->checked=r->show_at;
 }else if(r->vcap&&t>=r->checked+200){
  r->checked=t;
  if(!mmi_vcap_owned())return fallback(r,"foreground");
  if(r->vcap==1&&t>=r->show_at+500){
   if(mmi_vcap_enable())return fallback(r,"videoctrl");
   r->vcap=2;
   fprintf(stderr,"oem_video=vcap_enabled position_ms=%u slots=%u visual_confirmation_required=1\n",ms,slots);
  }
 }
 return 0;
}
static int configure(void *v,const mmi_avc_config *cfg,const unsigned char *s,size_t n){
 struct route *r=v;
 if(r->hw){stop(r);forget(r);}
 r->width=r->height=r->waiting=0;
 r->eligible=!r->attempted&&cfg->profile==66&&cfg->level<=30&&cfg->sps_count==1&&cfg->pps_count==1&&n<=sizeof r->cfg;
 if(r->eligible){r->info=*cfg;r->cn=n;memcpy(r->cfg,s,n);}
 return r->sw.configure(r->sw.context,cfg,s,n);
}
static int hold(struct route *r,const unsigned char *s,size_t n){
 unsigned len=(unsigned)n;
 if(movie_idr(s,n)){r->used=0;r->retained=0;}
 if(++r->retained>90)return -1;
 if(n+4>CACHE-r->used)return -1;
 memcpy(r->cache+r->used,&len,4);r->used+=4;
 memcpy(r->cache+r->used,s,n);r->used+=n;return 0;
}
static int frame(void *v,const unsigned char *s,size_t n,uint64_t ns){
 struct route *r=v;
 if(r->hw){
  if(!hold(r,s,n)){
   if(player_push(r->hw,s,n))return fallback(r,"slot_or_backpressure");
   return route_poll(r);
  }
  if(fallback(r,"cache_limit"))return -1;
 }
 if(r->waiting&&!movie_idr(s,n))return 0;
 r->waiting=0;
 /* One actual software IDR validates dimensions and starts presentation.
  * Subsequent access units bypass software entirely while HW is healthy. */
 if(r->sw.frame(r->sw.context,s,n,ns))return -1;
 if(!r->eligible||r->attempted||!movie_idr(s,n)||!r->width)return 0;
 r->attempted=1;
 if(r->width!=720||r->height!=432){
  fprintf(stderr,"oem_skip=dimensions width=%u height=%u\n",r->width,r->height);return 0;
 }
 r->start=r->time_at=r->read_at=player_clock();
 r->cache=malloc(CACHE);
 if(!r->start||!r->cache||hold(r,s,n)||!(r->hw=player_start(r->cfg,r->cn,s,n))){
  forget(r);fprintf(stderr,"oem_skip=start_failed\n");return 0;
 }
 fprintf(stderr,"oem_video=live_start width=720 height=432 fps=15\n");return 0;
}
struct route *route_create(const struct cp_screen_decoder *sw,struct cp_screen_decoder *dst,void *ctx,int (*release)(void *)){
 struct route *r=calloc(1,sizeof(*r));if(!r)return NULL;
 r->sw=*sw;r->context=ctx;r->release=release;
 dst->context=r;dst->configure=configure;dst->frame=frame;return r;
}
