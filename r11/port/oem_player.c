/* SPDX-License-Identifier: GPL-3.0-only
 * QNX 6.3 SH. Private per-stream graph and read-only, seekable RAM resource.
 * io-media ABI reference: rivit98/audi-MMI-tools 2dec934, src/common/iom.h.
 * Never block the USB event loop waiting for the media server.
 */
#define _QNX_SOURCE 1
#define _POSIX_C_SOURCE 200112L
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <sys/resmgr.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/uio.h>
#include <devctl.h>
#include <pthread.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include "movie.h"
#include "audio_ring.h"
#include "oem_player.h"
#define RING 24
#define BARRIER() __asm__ __volatile__("":::"memory")
struct player{
 pid_t child;
 unsigned audio,tone;
 struct audio_ring ring;
 volatile unsigned published,consumed,position,stop;
 unsigned char header[HEADER],slots[RING][SLOT];
};
static struct player *shared;
static char url[96];
uint64_t player_clock(void){
 struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
 return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static void die(const char *stage,int rc){
 fprintf(stderr,"oem_worker_error=%s rc=%d\n",stage,rc);_exit(1);
}
static void delay_ms(unsigned ms){
 struct timespec t={0,0};t.tv_nsec=ms*1000000;nanosleep(&t,NULL);
}
/* Exactly one writer and one reader on single-core SH. Publish aligned
 * sequence words after copies. The producer never overwrites unread slots. */
int player_push(struct player *p,const unsigned char *s,size_t n){
 unsigned j=p->published;
 if(j>=COUNT||j-p->consumed>=RING)return -1;
 if(movie_slot(p->slots[j%RING],s,n))return -1;
 BARRIER();p->published=j+1;return 0;
}
static int read_movie(resmgr_context_t *c,io_read_t *msg,iofunc_ocb_t *ocb){
 unsigned kind=msg->i.xtype&_IO_XTYPE_MASK,at,j,n,skip,limit,waited=0;
 int rc=iofunc_read_verify(c,msg,ocb,NULL);
 int64_t off=ocb->offset;
 const unsigned char *src;
 static unsigned char reply[SLOT];
 if(rc)return rc;
 if(kind==_IO_XTYPE_OFFSET)off=((struct _xtype_offset *)(&msg->i+1))->offset;
 else if(kind!=_IO_XTYPE_NONE)return ENOSYS;
 if(off<0)return EINVAL;
 if(off>=MOVIE_LENGTH||!msg->i.nbytes){_IO_SET_READ_NBYTES(c,0);return _RESMGR_NPARTS(0);}
 at=(unsigned)off;n=msg->i.nbytes;
 if(shared->audio){
  int got;
  if(n>sizeof reply)n=sizeof reply;
  while((got=audio_read(&shared->ring,at,reply,n))==-2){
   if(shared->stop||waited++>=500)return EIO;
   delay_ms(4);
  }
  if(got<0)return EIO;
  if(MsgReply(c->rcvid,got,reply,got)==0&&kind==_IO_XTYPE_NONE)ocb->offset=off+got;
  return _RESMGR_NOREPLY;
 }
 if(at<HEADER){
  limit=HEADER-at;src=shared->header+at;
 }else{
  j=(at-HEADER)/SLOT;skip=(at-HEADER)%SLOT;limit=SLOT-skip;
  if(j>=shared->published+150){ /* Demuxer probing the tail. */
   memset(reply,0,limit);src=reply;
  }else{
   while(j>=shared->published){
    if(shared->stop||waited++>=400)return EIO;
    delay_ms(5);
   }
   BARRIER();
   if(j+RING<shared->published)return EIO;
   src=shared->slots[j%RING]+skip;
   if(n>limit)n=limit;
   memcpy(reply,src,n);BARRIER();
   if(j+RING<shared->published)return EIO;
   src=reply;
   if(n==limit&&j+1>shared->consumed)shared->consumed=j+1;
  }
 }
 if(n>limit)n=limit;
 if(MsgReply(c->rcvid,n,src,n)==0&&kind==_IO_XTYPE_NONE)ocb->offset=off+n;
 return _RESMGR_NOREPLY;
}
static void *graph(void *unused){
 char path[128];
 const char *sink=shared->audio?"mixer:DSPOUT_TDM1_20_SAD?delay=130":"mixer:DSPOUT_TDM2_20?delay=130";
 int fd,v,rc,id=-1,one=1;
 uint64_t track=1;struct iovec vec[2];unsigned char events[2048];
 (void)unused;
 snprintf(path,sizeof path,"/dev/io-media/graphs/trackplayer/r10_%ld",(long)getpid());
 fd=open(path,O_RDWR|O_CREAT|O_EXCL,0626);if(fd<0)die("graph_open",errno);
 v=1;rc=devctl(fd,0xc0040f00,&v,4,NULL);
 if(rc){unlink(path);die("create",rc);}
 v=1000;if((rc=devctl(fd,0x80040f0b,&v,4,NULL)))die("rate",rc);
 v=250;if((rc=devctl(fd,0x80040f0c,&v,4,NULL)))die("notify",rc);
 SETIOV(&vec[0],&one,4);SETIOV(&vec[1],sink,strlen(sink)+1);
 if((rc=devctlv(fd,0x80080f20,2,0,vec,NULL,&id)))die("output",rc);
 SETIOV(&vec[0],&track,8);SETIOV(&vec[1],url,strlen(url)+1);
 if((rc=devctlv(fd,0x80040f01,2,0,vec,NULL,NULL)))die("input",rc);
 if((rc=devctl(fd,0xf06,NULL,0,NULL)))die("play",rc);
 fprintf(stderr,"oem_graph=playing output=%s\n",sink);
 while(!shared->stop&&getppid()>1){
  int i=0,n=_readx(fd,events,sizeof events,0x4000,NULL,0);
  if(n<0&&errno!=EAGAIN&&errno!=EINTR)die("events",errno);
  while(i+8<=n){
   unsigned len,type;memcpy(&len,events+i,4);memcpy(&type,events+i+4,4);
   if(len<8||len>(unsigned)(n-i))die("event_size",len);
   if(shared->audio&&shared->tone&&(type==1||type==5)){
    if(type==5){shared->position=1500;close(fd);_exit(0);}
   }else if(type==1||type==5||type==8)die("event",type);
   if(type==2&&len>=24){
    int64_t pos;memcpy(&pos,events+i+16,8);
    if(pos>0&&pos<=(shared->audio?12000000:(int64_t)COUNT*1000/15))shared->position=(unsigned)pos;
   }
   i+=len;
  }
  delay_ms(15);
 }
 close(fd);_exit(0);return NULL;
}
static void serve(struct player *p){
 static iofunc_attr_t attr;
 static resmgr_connect_funcs_t con;
 static resmgr_io_funcs_t io;
 dispatch_t *d;dispatch_context_t *c;resmgr_attr_t opts;pthread_t thread;
 int fd;
 shared=p;
 for(fd=0;fd<1024;fd++)if(fd!=2)close(fd);
 signal(SIGALRM,SIG_DFL);alarm(10);
 snprintf(url,sizeof url,"/dev/mmi-r10-%ld.%s",(long)getpid(),p->audio?"wav":"mp4");
 d=dispatch_create();if(!d)die("dispatch",errno);
 iofunc_func_init(_RESMGR_CONNECT_NFUNCS,&con,_RESMGR_IO_NFUNCS,&io);
 io.read=read_movie;
 iofunc_attr_init(&attr,S_IFREG|0444,NULL,NULL);attr.nbytes=p->audio?AUDIO_HEAD+p->ring.length:MOVIE_LENGTH;
 memset(&opts,0,sizeof opts);opts.nparts_max=1;opts.msg_max_size=2048;
 if(resmgr_attach(d,&opts,url,_FTYPE_ANY,0,&con,&io,&attr)<0)die("attach",errno);
 c=dispatch_context_alloc(d);if(!c)die("context",errno);
 if(pthread_create(&thread,NULL,graph,NULL))die("thread",errno);
 for(;;){
  c=dispatch_block(c);if(!c)die("dispatch_block",errno);
  if(getppid()<=1||p->stop)_exit(0);
  dispatch_handler(c);alarm(10);
 }
}
static struct player *launch(const unsigned char *cfg,size_t cn,const unsigned char *s,size_t n,unsigned hz,int tone){
 struct player *p=mmap(NULL,sizeof(*p),PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANON,-1,0);
 pid_t child;
 if(p==MAP_FAILED)return NULL;
 memset(p,0,sizeof(*p));
 p->audio=hz;p->tone=tone;
 if(hz){
  if(audio_init(&p->ring,hz,tone))goto failed;
 }else if(movie_init(p->header,cfg,cn)||player_push(p,s,n))goto failed;
 child=fork();if(child<0)goto failed;
 if(!child){serve(p);_exit(1);}
 p->child=child;return p;
failed:munmap(p,sizeof(*p));return NULL;
}
struct player *player_audio_start(unsigned hz,int tone){
 return launch(NULL,0,NULL,0,hz,tone);
}
int player_audio_write(struct player *p,const void *data,size_t n){
 return audio_append(&p->ring,data,n);
}
struct player *player_start(const unsigned char *cfg,size_t cn,const unsigned char *s,size_t n){
 return launch(cfg,cn,s,n,0,0);
}
int player_status(struct player *p,unsigned *ms,unsigned *slots){
 int st;pid_t r;
 *ms=p->position;*slots=p->audio?p->ring.consumed:p->consumed;
 if(p->child<=0)return -1;
 r=waitpid(p->child,&st,WNOHANG);
 if(r>0||(r<0&&errno==ECHILD)){
  fprintf(stderr,"oem_worker_exit=%d\n",r>0?st:-1);p->child=-1;return -1;
 }
 return 0;
}
void player_stop(struct player *p){
 int st,i;
 if(!p)return;
 p->stop=1;
 if(p->child>0){
  pid_t r=0;
  for(i=0;i<5;i++){r=waitpid(p->child,&st,WNOHANG);if(r!=0)break;delay_ms(5);}
  if(!r||(r<0&&errno==EINTR)){
   kill(p->child,SIGKILL);
   while(waitpid(p->child,&st,0)<0&&errno==EINTR){}
  }
 }
 munmap(p,sizeof(*p));
}
