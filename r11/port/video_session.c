/* SPDX-License-Identifier: GPL-3.0-only. Isolated integration candidate. */
#include "video_session.h"
#include "video_route.h"
#include "monocypher.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
struct mmi_video_session {
 struct cp_airplay *control;struct cp_screen *screen;struct cp_h264 *decoder;struct route *route;
 struct mmi_video_output out;uint64_t id,frames;
 unsigned width,height;int attempted,recording,opened,closed,busy,cancelled;
};
static int permitted(struct mmi_video_session *s,unsigned char key[32]) {
 return cp_airplay_verified(s->control) && !cp_airplay_stream_key(s->control,s->id,1,key);
}
void mmi_video_abort(struct mmi_video_session *s) {
 if(!s||s->closed)return;if(s->busy){s->cancelled=1;return;}s->closed=1;s->recording=0;
 cp_screen_destroy(s->screen);s->screen=NULL;
 route_free(s->route);s->route=NULL;
 cp_h264_destroy(s->decoder);s->decoder=NULL;
 if(s->opened){s->opened=0;s->out.close(s->out.context);}
}
static int fail(struct mmi_video_session *s) {mmi_video_abort(s);return -1;}
static int output(void *v,const struct cp_h264_picture *p) {
 struct mmi_video_session *s=v;unsigned char key[32]={0};int ok;
 if(s->closed||s->cancelled||!s->recording||p->error_macroblocks)return -1;
 ok=permitted(s,key);crypto_wipe(key,32);if(!ok)return -1;
 route_size(s->route,p->width,p->height);if(route_silent(s->route))return 0;
 if(!s->opened) {
  s->opened=1;s->width=p->visible_width;s->height=p->visible_height;
  if(s->out.open(s->out.context,s->width,s->height)){
   fprintf(stderr,"receiver_component_failure=display_open width=%u height=%u\n",s->width,s->height);return -1;
  }
 }
 if(s->cancelled)return -1;
 ok=permitted(s,key);crypto_wipe(key,32);if(!ok)return -1;
 if(p->visible_width!=s->width||p->visible_height!=s->height){fprintf(stderr,"receiver_component_failure=video_dimensions_changed\n");return -1;}
 if(s->out.picture(s->out.context,p)){fprintf(stderr,"receiver_component_failure=display_present\n");return -1;}
 ++s->frames;return 0;
}
struct mmi_video_session *mmi_video_create(struct cp_airplay *control,const struct mmi_video_output *out) {
 struct mmi_video_session *s;if(!control||!out||!out->open||!out->picture||!out->close)return NULL;
 s=calloc(1,sizeof(*s));if(!s)return NULL;s->control=control;s->out=*out;return s;
}
static int release_soft(void *v){
 struct mmi_video_session *s=v;
 if(s->opened){s->out.close(s->out.context);s->opened=0;}
 return s->cancelled?-1:0;
}
int mmi_video_tick(struct mmi_video_session *s){
 unsigned char key[32]={0};int ok,rc;
 if(!s||s->closed||!s->recording)return -1;
 if(!route_running(s->route))return 0;
 ok=permitted(s,key);crypto_wipe(key,32);if(!ok)return fail(s);
 s->busy=1;rc=route_poll(s->route);s->busy=0;
 return rc||s->cancelled?fail(s):0;
}
int mmi_video_start(struct mmi_video_session *s,uint64_t id) {
 unsigned char key[32]={0};struct cp_screen_decoder backend,sw;
 if(!s||s->closed)return -1;if(s->attempted)return fail(s);
 s->attempted=1;s->id=id;
 if(!permitted(s,key)){crypto_wipe(key,32);return fail(s);}
 s->decoder=cp_h264_create(output,s);
 if(!s->decoder||cp_h264_screen_decoder(s->decoder,&sw)||!(s->route=route_create(&sw,&backend,s,release_soft))){crypto_wipe(key,32);return fail(s);}
 s->screen=cp_screen_create(key,524288,&backend);crypto_wipe(key,32);
 if(!s->screen)return fail(s);return 0;
}
int mmi_video_record(struct mmi_video_session *s) {
 unsigned char key[32]={0};int ok;
 if(!s||s->closed)return -1;ok=s->screen&&permitted(s,key);crypto_wipe(key,32);
 if(!ok)return fail(s);s->recording=1;return 0;
}
int mmi_video_feed(struct mmi_video_session *s,const unsigned char *data,size_t n) {
 unsigned char key[32]={0};int ok,rc;
 if(!s||s->closed)return -1;
 ok=s->recording&&n<=262144&&permitted(s,key);crypto_wipe(key,32);
 if(!ok)return fail(s);
 s->busy=1;rc=cp_screen_feed(s->screen,data,n);s->busy=0;
 if(rc||s->cancelled)return fail(s);return 0;
}
int mmi_video_eof(struct mmi_video_session *s) {
 unsigned char key[32]={0};int ok,rc;
 if(!s||s->closed)return -1;
 ok=s->recording&&permitted(s,key);crypto_wipe(key,32);
 if(!ok)return fail(s);
 s->busy=1;rc=cp_screen_eof(s->screen);if(!rc)rc=cp_h264_flush(s->decoder);s->busy=0;
 if(rc||s->cancelled)return fail(s);mmi_video_abort(s);return 0;
}
uint64_t mmi_video_frames(const struct mmi_video_session *s) {return s?s->frames:0;}
void mmi_video_destroy(struct mmi_video_session *s) {
 if(!s)return;mmi_video_abort(s);cp_airplay_destroy(s->control);
 crypto_wipe(s,sizeof(*s));free(s);
}
