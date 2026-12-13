/* Local video experiment: owned surfaces only, observed-state restoration. */
#define _POSIX_C_SOURCE 200112L
#include <stdint.h>
#include "gf_stream.h"
#include "oem_player.h"
#include <dlfcn.h>
#include <sys/neutrino.h>
#include <sys/wait.h>
#include <devctl.h>
#include <time.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/utsname.h>

#define printf(...) fprintf(stderr,__VA_ARGS__)
#define puts(s) fprintf(stderr,"%s\n",s)
static uint32_t step(uint32_t c,unsigned char b) {
 unsigned i;c^=(uint32_t)b<<24;for(i=0;i<8;i++)c=(c<<1)^((c&UINT32_C(0x80000000))?UINT32_C(0x04c11db7):0);return c;
}

#define TEST_ID 5066057
static int timeout_message(void) {
 uint64_t t=UINT64_C(500000000);
 return TimerTimeout(CLOCK_MONOTONIC,_NTO_TIMEOUT_SEND|_NTO_TIMEOUT_REPLY,NULL,&t,NULL);
}
static int snapshot(char *s,size_t size) {
 int fd;ssize_t n;fd=open("/dev/layermanager",O_RDONLY|O_NONBLOCK);if(fd<0)return -1;
 if(timeout_message()==-1){close(fd);return -1;}n=read(fd,s,size-1);close(fd);
 if(n<=0 || (size_t)n>=size-1)return -1;s[n]=0;
 return strstr(s,"Displayables")&&strstr(s,"Displays")?0:-1;
}
static int control(uint32_t cmd,void *p,size_t size) {
 int fd,rc;fd=open("/dev/layermanager",O_RDWR|O_NONBLOCK);if(fd<0)return -1;
 if(timeout_message()==-1){close(fd);return -1;}rc=devctl(fd,(int)cmd,p,size,NULL);close(fd);return rc;
}


static uint32_t original_id;
static int show_one(uint32_t id) {uint32_t p[3]={0,1,0};p[2]=id;return control(UINT32_C(0x800c0505),p,12);}
static uint32_t load32(const unsigned char *p) {return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static uint64_t now_ns(void) {struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec*1000000000+(unsigned)t.tv_nsec;}
static unsigned char clamp8(int x) {return x<0?0:x>255?255:(unsigned char)x;}
static struct backend {
 void *lib,*dev,*surface[2],*ctx[2];int sid[2],shown;unsigned frames;uint64_t started;
 unsigned char *rgba;
 int (*dev_attach)(void **,const char *,void *);void (*dev_detach)(void *);
 int (*surface_attach)(void **,void *,uint32_t);void (*surface_free)(void *);void *(*surface_info)(void *,void *);
 int (*context_create)(void **);void (*context_free)(void *);int (*context_surface)(void *,void *);
 int (*begin)(void *);void (*end)(void *);int (*finish)(void *);
 int (*image)(void *,const unsigned char *,uint32_t,unsigned,int,int,unsigned,unsigned,unsigned);
} g;
static int frame(void *unused,const struct cp_h264_picture *p) {
 struct {uint32_t v[4],guard;} vfb={{TEST_ID,UINT32_C(0xffffffff),0,0},UINT32_C(0xa55a5aa5)};
 union {uint32_t align;unsigned char b[128];} info;
 unsigned x,y,sx,sy,i;int slot,rc,begun=0;uint32_t id=TEST_ID;
 (void)unused;
 if(p->visible_width!=p->width||p->visible_height!=p->height||p->left||p->top||!((p->width==800&&p->height==480)||(p->width==720&&p->height==432)))return -1;
 if(control(UINT32_C(0xc0100503),vfb.v,16)||vfb.guard!=UINT32_C(0xa55a5aa5))return -1;
 slot=(int)vfb.v[1]==g.sid[0]?0:(int)vfb.v[1]==g.sid[1]?1:-1;if(slot<0)return -1;
 if(!g.surface[slot]) {
  if(g.surface_attach(&g.surface[slot],g.dev,vfb.v[1])||!g.surface[slot])return -1;
  memset(info.b,0xa5,128);if(g.surface_info(g.surface[slot],info.b)!=info.b)return -1;
  for(i=44;i<128;i++)if(info.b[i]!=0xa5)return -1;
  if(load32(info.b)!=vfb.v[1]||load32(info.b+4)!=320||load32(info.b+8)!=192||load32(info.b+12)!=0x1420||load32(info.b+16)<1280)return -1;
  if(g.context_create(&g.ctx[slot])||!g.ctx[slot]||g.context_surface(g.ctx[slot],g.surface[slot]))return -1;
 }
 for(y=0;y<192;y++)for(x=0;x<320;x++) {
  size_t at=((size_t)y*320+x)*4,uv;
  int c,d,e;sx=x*p->width/320;sy=y*p->height/192;uv=(sy/2)*(p->width/2)+sx/2;
  c=(int)p->i420[sy*p->width+sx]-16;
  d=(int)p->i420[p->width*p->height+uv]-128;
  e=(int)p->i420[p->width*p->height*5/4+uv]-128;
  g.rgba[at]=clamp8((298*c+516*d+128)>>8);
  g.rgba[at+1]=clamp8((298*c-100*d-208*e+128)>>8);
  g.rgba[at+2]=clamp8((298*c+409*e+128)>>8);g.rgba[at+3]=255;
 }
 if(g.begin(g.ctx[slot]))return -1;begun=1;
 rc=g.image(g.ctx[slot],g.rgba,0x1420,1280,0,0,320,192,0);
 if(!rc)rc=g.finish(g.ctx[slot]);
 if(begun)g.end(g.ctx[slot]);if(rc)return -1;
 if(control(UINT32_C(0x80040504),&id,4))return -1;
 if(!g.shown){g.shown=1;if(show_one(TEST_ID))return -1;puts("display_frame_visible=1 source=decoder");}
 ++g.frames;
 if(g.frames%15==0)printf("video_frames_presented=%u\n",g.frames);

 return 0;
}

static char saved_state[32768];static int registered,cleanup_result;
static long manager_pid;static pid_t restore_guard=-1;
static int continuous,guard_writer=-1;
static int foreground(const char *snapshot_text,uint32_t *id){
 const char *row=strstr(snapshot_text,"Layer 0 -> gf index: 7, state: attached to displayable:");
 unsigned current;
 if(!row||sscanf(row,"Layer 0 -> gf index: 7, state: attached to displayable: %u",&current)!=1)return -1;
 *id=(uint32_t)current;return 0;
}
/* On normal teardown the parent releases its display before closing the pipe.
 * On process exit the OS closes the writer even if the parent could not clean up. */
static int video_layer,vcap_on;
static int capture(int on){
 int data[2]={1,on},zero=0,rc;
 int fd=open("/dev/videoctrl",O_RDWR|O_NONBLOCK);if(fd<0)return -1;
 rc=timeout_message()==-1||devctl(fd,0x80080501,data,8,NULL);
 if(timeout_message()==-1||devctl(fd,0x8008050b,data,8,NULL))rc=-1;
 if(timeout_message()==-1||devctl(fd,0x80040507,&zero,4,NULL))rc=-1;
 close(fd);return rc;
}
static int arm_display_guard(void){
 int ends[2],fd;pid_t child;
 if(pipe(ends))return -1;
 if(fcntl(ends[1],F_SETFD,FD_CLOEXEC)<0||(!continuous&&fcntl(ends[0],F_SETFL,O_NONBLOCK)<0)){
  close(ends[0]);close(ends[1]);return -1;
 }
 child=fork();
 if(child<0){close(ends[0]);close(ends[1]);return -1;}
 if(child==0){
  static char observed[32768];char end_marker;
  uint32_t id=TEST_ID,current;unsigned elapsed=0;
  signal(SIGALRM,SIG_DFL);alarm(0);
  close(ends[1]);for(fd=0;fd<1024;fd++)if(fd!=ends[0]&&fd!=2)close(fd);
  while(read(ends[0],&end_marker,1)<0){
   if(errno==EINTR)continue;
   if(errno!=EAGAIN||elapsed>=8)break;
   sleep(1);elapsed++;
  }
  close(ends[0]);alarm(4);
  if(snapshot(observed,sizeof observed))_exit(1);
  if(!strstr(observed,"Displayable id: 5066057\n"))_exit(0);
  if(foreground(observed,&current))_exit(1);
  if(current==TEST_ID&&video_layer)capture(0);
  if(current==TEST_ID&&show_one(original_id))_exit(1);
  _exit(control(UINT32_C(0x80040501),&id,4)?1:0);
 }
 close(ends[0]);guard_writer=ends[1];restore_guard=child;return 0;
}
static int fingerprint(void) {
 struct utsname u;char path[80];unsigned j;int fd;unsigned char bytes[2048];
 uint32_t left=210540,crc=0,tail;ssize_t n;
 if(uname(&u)||strcmp(u.sysname,"QNX")||strcmp(u.machine,"HB_SH7785")||manager_pid<2||manager_pid>100000000)return -1;
 snprintf(path,sizeof(path),"/proc/%ld/as",manager_pid);fd=open(path,O_RDONLY);if(fd<0)return -1;
 if(lseek(fd,(off_t)UINT32_C(134479872),SEEK_SET)==(off_t)-1){close(fd);return -1;}
 while(left){n=read(fd,bytes,left>sizeof(bytes)?sizeof(bytes):left);if(n<=0){close(fd);return -1;}for(j=0;j<(unsigned)n;j++)crc=step(crc,bytes[j]);left-=(uint32_t)n;}
 close(fd);tail=210540;while(tail){crc=step(crc,(unsigned char)tail);tail>>=8;}crc=~crc;
 printf("stream_lmgr_rx_match=%u\n",crc==UINT32_C(2659042605));return crc==UINT32_C(2659042605)?0:-1;
}
static int stream_open(void *unused,unsigned width,unsigned height) {
 char *display;const char *line,*f,*b,*limit;unsigned observed;int i;
 struct {uint32_t v[5],guard;} req={{TEST_ID,320,192,2,0},UINT32_C(0xa55a5aa5)};
 union {uint32_t align;unsigned char b[128];} info;
 static char during[32768];(void)unused;
 if(!((width==800&&height==480)||(width==720&&height==432))||fingerprint()||snapshot(saved_state,sizeof(saved_state))||strstr(saved_state,"Displayable id: 5066057\n"))return -1;
 display=strstr(saved_state,"The displays are not locked");if(!display)return -1;
 line=strstr(display,"Layer 0 -> gf index: 7, state: attached to displayable:");
 if(!line||sscanf(line,"Layer 0 -> gf index: 7, state: attached to displayable: %u",&observed)!=1)return -1;
 for(i=1;i<8;i++){char name[40];const char *nl,*na;snprintf(name,sizeof(name),"Layer %d -> gf index:",i);line=strstr(display,name);if(!line)return -1;nl=strchr(line,10);na=strstr(line,"state: not attached");if(!nl||!na||na>nl)return -1;}
 if(observed!=16)return -1;
 if(video_layer){req.v[1]=800;req.v[2]=480;req.v[3]=0x101;}
 original_id=observed;
 if(arm_display_guard())return -1;
 if(control(UINT32_C(0xc0140500),req.v,20)||!req.v[4])return -1;
 registered=1;
 if(req.guard!=UINT32_C(0xa55a5aa5)||snapshot(during,sizeof(during)))return -1;
 line=strstr(during,"Displayable id: 5066057\n");if(!line)return -1;
 if(video_layer){
  uint32_t current;
  if(foreground(during,&current)||current!=original_id)return -1;
  g.shown=1;g.started=now_ns();return show_one(TEST_ID);
 }
 limit=strstr(line+1,"Displayable id:");
 f=strstr(line,"Front surface uid:");b=strstr(line,"Back surface uid:");if(!f||!b)return -1;
 if(limit&&(f>=limit||b>=limit))return -1;
 f=strstr(f,"sid:");b=strstr(b,"sid:");if(!f||!b||sscanf(f,"sid: %d",&g.sid[0])!=1||sscanf(b,"sid: %d",&g.sid[1])!=1||g.sid[0]<0||g.sid[1]<0||g.sid[0]==g.sid[1])return -1;
 g.rgba=malloc(320*192*4);if(!g.rgba)return -1;
 g.lib=dlopen("/usr/lib/libgf.so.1",RTLD_NOW|RTLD_LOCAL);if(!g.lib)return -1;
#define FN(var,name) do {void *sym=dlsym(g.lib,name);if(sizeof(g.var)!=sizeof(sym))return -1;memcpy(&g.var,&sym,sizeof(g.var));if(!g.var)return -1;} while(0)
 FN(dev_attach,"gf_dev_attach");FN(dev_detach,"gf_dev_detach");FN(surface_attach,"gf_surface_attach_by_sid");FN(surface_free,"gf_surface_free");FN(surface_info,"gf_surface_get_info");FN(context_create,"gf_context_create");FN(context_free,"gf_context_free");FN(context_surface,"gf_context_set_surface");FN(begin,"gf_draw_begin");FN(end,"gf_draw_end");FN(finish,"gf_draw_finish");FN(image,"gf_draw_image");
#undef FN
 memset(info.b,0xa5,sizeof(info.b));if(g.dev_attach(&g.dev,"10de,0187,0",info.b)||!g.dev)return -1;
 for(i=36;i<128;i++)if(info.b[i]!=0xa5)return -1;
 g.started=now_ns();return g.started?0:-1;
}
static int stream_picture(void *unused,const struct cp_h264_picture *p) {
 uint64_t now=now_ns();if(!now||now<g.started||(!continuous&&now-g.started>=UINT64_C(5000000000)))return -1;
 return frame(unused,p);
}
static void stream_close(void *unused) {
 static char after[32768];uint32_t id=TEST_ID,current=0,expected=original_id;int i,status,restore=0,unregister=0;char *a,*b;(void)unused;
 if(g.shown){
  if(snapshot(after,sizeof after)||foreground(after,&current))restore=-1;
  else if(current==TEST_ID){if(vcap_on&&capture(0))restore=-1;if(show_one(original_id))restore=-1;}
  else expected=current;
 }
 for(i=0;i<2;i++){if(g.ctx[i]&&g.context_free)g.context_free(g.ctx[i]);if(g.surface[i]&&g.surface_free)g.surface_free(g.surface[i]);}
 if(g.dev&&g.dev_detach)g.dev_detach(g.dev);if(g.lib)dlclose(g.lib);free(g.rgba);
 if(registered){unregister=control(UINT32_C(0x80040501),&id,4);a=strstr(saved_state,"The displays are not locked");
  if(snapshot(after,sizeof(after))||(b=strstr(after,"The displays are not locked"))==NULL||!a||
     (continuous?(foreground(after,&current)||current!=expected):strcmp(a,b))||strstr(after,"Displayable id: 5066057\n"))cleanup_result=-1;
 }
 if(restore||unregister)cleanup_result=-1;
 if(guard_writer>=0){close(guard_writer);guard_writer=-1;}
 if(restore_guard>0){
  pid_t waited;do{waited=waitpid(restore_guard,&status,0);}while(waited<0&&errno==EINTR);
  if(waited!=restore_guard||!WIFEXITED(status)||WEXITSTATUS(status))cleanup_result=-1;
  restore_guard=-1;
 }
 printf("stream_display_close restore_rc=%d unregister_rc=%d cleanup_verified=%u\n",restore,unregister,cleanup_result==0);
 memset(&g,0,sizeof(g));registered=0;
}
int mmi_vcap_owned(void){
 static char state[32768];uint32_t current;
 return video_layer&&registered&&!snapshot(state,sizeof state)&&strstr(state,"The displays are not locked")&&
  !foreground(state,&current)&&current==TEST_ID;
}
int mmi_vcap_enable(void){
 if(!mmi_vcap_owned())return -1;
 vcap_on=1;return capture(1);
}
int mmi_vcap_close(void){
 if(video_layer)stream_close(NULL);
 video_layer=vcap_on=0;return cleanup_result;
}
int mmi_vcap_open(void){
 if(registered||g.lib||cleanup_result)return -1;
 video_layer=1;
 if(stream_open(NULL,720,432)){mmi_vcap_close();return -1;}
 return 0;
}
int mmi_gf_stream_output(long pid,struct mmi_video_output *output,int keep_running) {
 if(!output||pid<2||registered||g.lib)return -1;
 manager_pid=pid;cleanup_result=0;continuous=keep_running;output->context=NULL;output->open=stream_open;output->picture=stream_picture;output->close=stream_close;return 0;
}
int mmi_gf_stream_cleanup_result(void){return cleanup_result;}
int mmi_gf_stream_expired(void){uint64_t now;if(!g.started||continuous)return 0;now=now_ns();return !now||now<g.started||now-g.started>=UINT64_C(5000000000);}
