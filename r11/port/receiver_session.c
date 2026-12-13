/* SPDX-License-Identifier: GPL-3.0-only. Protocol/socket/video integration. */
#include "receiver_session.h"
#include "video_tcp.h"
#include "music.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct mmi_receiver_session {
 struct cp_airplay_config original;struct cp_wired *wired;struct cp_airplay *control;
 struct mmi_video_session *video;struct mmi_video_tcp *tcp;
 struct mmi_music *music;
 uint64_t now;int configured,initialized,closed,failed,recording;
};
void mmi_receiver_music(struct mmi_receiver_session *s,struct mmi_music *music)
{
    s->music=music;
}
static int authorized(void *v) {
 enum cp_wired_state state=cp_wired_state(((struct mmi_receiver_session *)v)->wired);
 return state==CP_W_AVAILABLE||state==CP_W_STARTED;
}
static void close_backend(void *v) {
 struct mmi_receiver_session *s=v;if(s->closed)return;s->closed=1;
 mmi_music_stop(s->music);
 mmi_video_tcp_close(s->tcp);mmi_video_abort(s->video);
 if(s->original.close)s->original.close(s->original.context);
}
static int send_control(void *v,const unsigned char *data,size_t n) {
 struct mmi_receiver_session *s=v;return s->original.send(s->original.context,data,n);
}
static int info(void *v,struct cp_plist *p) {
 struct mmi_receiver_session *s=v;return s->original.info?s->original.info(s->original.context,p):-1;
}
/* Reject duplicate requested keys; do not silently take the first value. */
static int unique(const struct cp_plist *p,int dict,const char *key) {
 int i,value,found=-1;size_t length,n=strlen(key);unsigned steps=0;
 if(dict<0||(unsigned)dict>=p->count||p->nodes[dict].kind!=CP_P_DICT)return -1;
 for(i=p->nodes[dict].child;i>=0;i=p->nodes[value].next){
  const unsigned char *b;if((unsigned)i>=p->count||++steps>CP_PLIST_NODES)return -1;
  value=p->nodes[i].next;if(value<0||(unsigned)value>=p->count)return -1;
  b=cp_plist_bytes(p,i,&length);if(!b||p->nodes[i].kind!=CP_P_STRING)return -1;
  if(length==n&&!memcmp(b,key,n)){if(found>=0)return -2;found=value;}
 }return found;
}
static int stop_music(void *v,const struct cp_plist *request)
{
    struct mmi_receiver_session *s=v;
    int arr=unique(request,0,"streams"),stream,type;
    if (arr<0 || request->nodes[arr].kind!=CP_P_ARRAY) return 0;
    stream=request->nodes[arr].child;
    if (stream<0 || request->nodes[stream].next!=-1) return 0;
    type=unique(request,stream,"type");
    if (type<0 || request->nodes[type].kind!=CP_P_UINT || request->nodes[type].integer!=100) return 0;
    mmi_music_stop(s->music);
    return 1;
}

static int setup(void *v,struct cp_airplay *control,const struct cp_plist *request,struct cp_plist *response)
{
    struct mmi_receiver_session *s=v;
    int streams,stream,type,id,arr,dict,have_music=0;
    unsigned port;
    if (s->closed || control!=s->control || !authorized(s)) return -1;
    streams=unique(request,0,"streams");
    if (streams==-1) {
        if (s->initialized || s->configured || !s->original.setup) return -1;
        if (s->original.setup(s->original.context,control,request,response)) return -1;
        s->initialized=1;
        return 0;
    }
    if (streams<0 || request->nodes[streams].kind!=CP_P_ARRAY ||
        request->nodes[streams].child<0) return -1;
    if (cp_plist_add(response,-1,CP_P_DICT,NULL,0,0)!=0 ||
        cp_plist_key(response,0,"streams")<0) return -1;
    arr=cp_plist_add(response,0,CP_P_ARRAY,NULL,0,0);
    if (arr<0) return -1;
    for (stream=request->nodes[streams].child;stream>=0;stream=request->nodes[stream].next) {
        type=unique(request,stream,"type");
        id=unique(request,stream,"streamConnectionID");
        if (type<0 || id<0 || request->nodes[type].kind!=CP_P_UINT ||
            request->nodes[id].kind!=CP_P_UINT) return -1;
        if (request->nodes[type].integer==100) {
            if (have_music || unique(request,stream,"audioFormat")<0) return -1;
            have_music=1;
            if (mmi_music_setup(s->music,control,request,stream,response,arr)<0) return -1;
            continue;
        }
        if (request->nodes[type].integer!=110 || s->configured) return -1;
        port=mmi_video_tcp_setup(s->tcp,request->nodes[id].integer,s->now);
        if (!port) return -1;
        dict=cp_plist_add(response,arr,CP_P_DICT,NULL,0,0);
        if (dict<0 || cp_plist_put(response,dict,"type",CP_P_UINT,NULL,0,110)<0 ||
            cp_plist_put(response,dict,"streamConnectionID",CP_P_UINT,NULL,0,request->nodes[id].integer)<0 ||
            cp_plist_put(response,dict,"dataPort",CP_P_UINT,NULL,0,port)<0) return -1;
        s->configured=1;
        if (s->recording && mmi_video_tcp_record(s->tcp)) return -1;
    }
    return 0;
}
static int record(void *v)
{
    struct mmi_receiver_session *s=v;
    if (!authorized(s) || (!s->configured && !s->initialized)) return -1;
    s->recording=1;
    return s->configured?mmi_video_tcp_record(s->tcp):0;
}
struct mmi_receiver_session *mmi_receiver_create(const struct cp_airplay_config *c,struct cp_wired *wired,
 const struct mmi_video_output *output,const char *local,const char *peer,uint64_t now) {
 struct mmi_receiver_session *s;struct cp_airplay_config config;
 if(!c||!wired||!output||!c->send)return NULL;s=calloc(1,sizeof(*s));if(!s)return NULL;
 s->original=*c;s->wired=wired;s->now=now;config=*c;config.context=s;
 config.send=send_control;config.authorized=authorized;config.info=info;config.setup=setup;config.record=record;config.stop_music=stop_music;config.close=close_backend;
 s->control=cp_airplay_create(&config,now);if(!s->control)goto failed;
 s->video=mmi_video_create(s->control,output);if(!s->video)goto failed;
 s->tcp=mmi_video_tcp_create(s->video,local,peer);if(!s->tcp)goto failed;return s;
failed:
 mmi_receiver_destroy(s);return NULL;
}
static int fail(struct mmi_receiver_session *s){if(s){s->failed=1;close_backend(s);}return -1;}
int mmi_receiver_control(struct mmi_receiver_session *s,const unsigned char *data,size_t n,uint64_t now) {
 if(!s||s->failed||s->closed)return -1;s->now=now;
 if(cp_airplay_feed(s->control,data,n,now))return fail(s);return 0;
}
int mmi_receiver_step(struct mmi_receiver_session *s,uint64_t now) {
 int r;if(!s||s->failed)return -1;if(s->closed)return 1;s->now=now;
 if(cp_airplay_tick(s->control,now))return fail(s);
 if(!s->configured)return 0;if(!authorized(s))return fail(s);
 r=mmi_video_tcp_step(s->tcp,now);if(r<0)return fail(s);if(r>0){close_backend(s);return 1;}return 0;
}
int mmi_receiver_eof(struct mmi_receiver_session *s) {
 if(!s||s->failed)return -1;
 /* An unfinished video stream is not a successful completed session. */
 if(!s->closed&&s->configured)return fail(s);
 return cp_airplay_eof(s->control)?fail(s):0;
}
uint64_t mmi_receiver_frames(const struct mmi_receiver_session *s){return s?mmi_video_frames(s->video):0;}
void mmi_receiver_destroy(struct mmi_receiver_session *s) {
 if(!s)return;close_backend(s);mmi_video_tcp_destroy(s->tcp);s->tcp=NULL;
 if(s->video)mmi_video_destroy(s->video);else cp_airplay_destroy(s->control);
 memset(s,0,sizeof(*s));free(s);
}
