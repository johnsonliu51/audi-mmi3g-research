/* Synthetic authorization seam; real screen crypto and H264 decoding below. */
#include "video_session.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct cp_airplay {int verified,authorized;};
static unsigned control_destroyed;
int cp_airplay_verified(const struct cp_airplay *c){return c&&c->verified;}
int cp_airplay_stream_key(struct cp_airplay *c,uint64_t id,int incoming,unsigned char key[32]) {
 unsigned i;if(!c||!c->verified||!c->authorized||id!=123||incoming!=1)return -1;
 for(i=0;i<32;i++)key[i]=(unsigned char)i;return 0;
}
void cp_airplay_destroy(struct cp_airplay *c){++control_destroyed;free(c);}
struct output {FILE *file;const char *mode;unsigned opened,closed,frames;struct mmi_video_session *session;struct cp_airplay *control;};
static int open_output(void *v,unsigned w,unsigned h){struct output *o=v;assert(w==800&&h==480);++o->opened;if(!strcmp(o->mode,"abort_in_open"))mmi_video_abort(o->session);return !strcmp(o->mode,"open_fail")?-1:0;}
static int picture(void *v,const struct cp_h264_picture *p) {
 struct output *o=v;assert(p->width==800&&p->height==480&&!p->left&&!p->top);
 assert(o->opened==1&&o->closed==0);++o->frames;
 if(!strcmp(o->mode,"render_fail"))return -1;
 assert(fwrite(p->i420,1,800*480*3/2,o->file)==800*480*3/2);
 if(!strcmp(o->mode,"abort_in_picture"))mmi_video_abort(o->session);
 if(!strcmp(o->mode,"revoke_in_picture"))o->control->authorized=0;
 return 0;
}
static void close_output(void *v){struct output *o=v;assert(o->opened==1&&o->closed==0);++o->closed;}
int main(int argc,char **argv) {
 struct cp_airplay *control;struct mmi_video_output backend;struct output out;
 struct mmi_video_session *session;FILE *file;unsigned char *input;long size;size_t pos,n;int rc=0;uint64_t frames;
 assert(argc==4);memset(&out,0,sizeof(out));out.mode=argv[1];out.file=fopen(argv[3],"wb");assert(out.file);
 file=fopen(argv[2],"rb");assert(file&&!fseek(file,0,SEEK_END));size=ftell(file);assert(size>0&&size<2097152&&!fseek(file,0,SEEK_SET));input=malloc((size_t)size);assert(input&&fread(input,1,(size_t)size,file)==(size_t)size);fclose(file);
 control=calloc(1,sizeof(*control));assert(control);out.control=control;control->verified=strcmp(out.mode,"unverified")!=0;control->authorized=strcmp(out.mode,"unauthorized")!=0;
 backend.context=&out;backend.open=open_output;backend.picture=picture;backend.close=close_output;
 session=mmi_video_create(control,&backend);assert(session);out.session=session;
 rc=mmi_video_start(session,!strcmp(out.mode,"wrong_id")?124:123);
 if(!rc&&!strcmp(out.mode,"double_start"))rc=mmi_video_start(session,123);
 if(!rc&&strcmp(out.mode,"no_record"))rc=mmi_video_record(session);
 if(!strcmp(out.mode,"revoked"))control->authorized=0;
 for(pos=0;pos<(size_t)size&&!rc;pos+=n){n=pos%4093+1;if(n>(size_t)size-pos)n=(size_t)size-pos;rc=mmi_video_feed(session,input+pos,n);}
 if(!rc)rc=mmi_video_eof(session);
 frames=mmi_video_frames(session);mmi_video_abort(session);mmi_video_abort(session);
 assert(mmi_video_feed(session,input,1)<0);
 mmi_video_destroy(session);assert(control_destroyed==1&&cp_h264_memory_current()==0);
 assert(out.closed==out.opened);
 if(!strcmp(out.mode,"abort_in_open"))assert(out.frames==0&&out.closed==1);
 if(!strcmp(out.mode,"revoke_in_picture"))assert(out.frames==1&&out.closed==1);
 if(!strcmp(out.mode,"good"))assert(!rc&&frames==30&&out.frames==30&&out.closed==1);
 else if(!strcmp(out.mode,"wire_failure"))assert(rc);
 else assert(rc);
 fprintf(stderr,"mode=%s result=%d frames=%lu output_frames=%u opens=%u closes=%u decoder_heap=0 synthetic_authorization_seam=1\n",out.mode,rc,(unsigned long)frames,out.frames,out.opened,out.closed);
 free(input);assert(!fclose(out.file));return rc?3:0;
}
