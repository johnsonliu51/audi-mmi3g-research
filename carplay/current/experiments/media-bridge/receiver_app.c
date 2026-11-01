/* SPDX-License-Identifier: GPL-3.0-only. Runnable experimental integration.
 * --offline-session is an EXPLICIT synthetic wired peer, never phone success.
 * Normal USB/identity modes retain the existing production checks. */
#define _POSIX_C_SOURCE 200112L
#include "receiver_session.h"
#include "cp_selftest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#else
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dlfcn.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "gf_stream.h"
#endif
#ifndef MMI_HOST_SESSION_TOOL
#define main mmi_legacy_main
#include "receiver_legacy.inc"
#undef main
#endif
struct experiment {
 unsigned char public_key[32];FILE *output;unsigned opens,closes,frames,backend_closes;
};
static int test_certificate(void *v,unsigned char *out,size_t cap,size_t *n){(void)v;if(cap<4)return -1;memcpy(out,"TEST",4);*n=4;return 0;}
static int test_signature(void *v,const unsigned char *p,size_t n,unsigned char *out,size_t cap,size_t *written){(void)v;(void)p;if(n!=32||cap<64)return -1;memset(out,0x42,64);*written=64;return 0;}
static int lookup_peer(void *v,const unsigned char *id,size_t n,unsigned char key[32]) {
 struct experiment *e=v;if(n!=10||memcmp(id,"controller",10))return -1;memcpy(key,e->public_key,32);return 0;
}
static int refuse_save(void *v,const unsigned char *id,size_t n,const unsigned char key[32]){(void)v;(void)id;(void)n;(void)key;return -1;}
static int packet(void *v,const unsigned char *p,size_t n) {
 unsigned char head[4];(void)v;if(n>262144)return -1;head[0]=(unsigned char)(n>>24);head[1]=(unsigned char)(n>>16);head[2]=(unsigned char)(n>>8);head[3]=(unsigned char)n;
 return fwrite(head,1,4,stdout)==4&&fwrite(p,1,n,stdout)==n&&!fflush(stdout)?0:-1;
}
static int session_info(void *v,struct cp_plist *p) {
 (void)v;return cp_plist_add(p,-1,CP_P_DICT,NULL,0,0)==0&&cp_plist_put(p,0,"testOnly",CP_P_BOOL,NULL,0,1)>0?0:-1;
}
static void backend_closed(void *v){++((struct experiment *)v)->backend_closes;}
static int output_open(void *v,unsigned w,unsigned h){struct experiment *e=v;if(w!=800||h!=480)return -1;++e->opens;return 0;}
static int output_picture(void *v,const struct cp_h264_picture *p) {
 struct experiment *e=v;if(p->width!=800||p->height!=480||p->left||p->top||++e->frames>60)return -1;
 return fwrite(p->i420,1,800*480*3/2,e->output)==800*480*3/2?0:-1;
}
static void output_close(void *v){++((struct experiment *)v)->closes;}
static struct cp_wired *test_wired(int authenticate) {
 struct cp_wired_config c;struct cp_wired *w;const unsigned char *p;size_t n;
 unsigned char challenge[36]={0,36,0,0};memset(&c,0,sizeof(c));
 c.name="TEST ONLY";c.model="Offline";c.manufacturer="Local";c.serial="SYNTHETIC";c.firmware="0.6";c.hardware="TEST";c.usb_interface=1;c.identity.certificate=test_certificate;c.identity.sign_digest=test_signature;
 w=cp_wired_create(&c,1);if(!w||!authenticate)return w;
#define MESSAGE(id,body,length,now) if(cp_wired_message(w,id,body,length,now))goto failed
#define DRAIN() if(cp_wired_take(w,&p,&n)!=1||cp_wired_consume(w))goto failed
 MESSAGE(0x1d00,NULL,0,2);DRAIN();MESSAGE(0x1d02,NULL,0,3);
 MESSAGE(0xaa00,NULL,0,4);DRAIN();MESSAGE(0xaa02,challenge,sizeof(challenge),5);DRAIN();MESSAGE(0xaa05,NULL,0,6);
#undef MESSAGE
#undef DRAIN
 if(cp_wired_state(w)!=CP_W_AVAILABLE)goto failed;return w;
failed:cp_wired_destroy(w);return NULL;
}
static void pause_one_ms(void) {
#ifdef _WIN32
 Sleep(1);
#else
 struct timespec t;t.tv_sec=0;t.tv_nsec=1000000;nanosleep(&t,NULL);
#endif
}
static uint64_t experiment_clock(void) {
#ifdef _WIN32
 return GetTickCount();
#else
 struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
 return (uint64_t)t.tv_sec*1000+(unsigned)t.tv_nsec/1000000;
#endif
}
#ifndef _WIN32
static int experiment_listener(void) {
 struct sockaddr_in local,peer;int server,client;socklen_t size=sizeof(peer);
 memset(&local,0,sizeof(local));local.sin_family=AF_INET;local.sin_port=htons(2325);local.sin_addr.s_addr=inet_addr("172.16.42.1");
 server=socket(AF_INET,SOCK_STREAM,0);if(server<0)return -1;
 if(bind(server,(struct sockaddr *)&local,sizeof(local))||listen(server,1)){close(server);return -1;}
 fputs("offline_test_listener=172.16.42.1:2325 peer=172.16.42.2 synthetic_only=1\n",stderr);
 client=accept(server,(struct sockaddr *)&peer,&size);close(server);
 if(client<0)return -1;
 if(size!=sizeof(peer)||peer.sin_family!=AF_INET||peer.sin_addr.s_addr!=inet_addr("172.16.42.2")){close(client);return -1;}
 if(dup2(client,0)<0||dup2(client,1)<0){close(client);return -1;}
 if(client>1)close(client);return 0;
}
/* Explicit synthetic experiment only. Hold this library reference so its RAND
 * state survives until the protocol objects finish. Never a production source. */
static void *seed_experiment(const char *library,const char *path) {
 struct stat before,after;unsigned char seed[64];size_t pos=0;ssize_t n;int fd;
 void *lib,*sym;void (*seed_fn)(const void *,int);int (*ready_fn)(void);volatile unsigned char *wipe=seed;
 if(strncmp(path,"/fs/tmpfs/mmi-entropy-",22)||strstr(path,"/../")||lstat(path,&before)||
    !S_ISREG(before.st_mode)||before.st_uid!=0||(before.st_mode&077)||before.st_size!=64)return NULL;
 fd=open(path,O_RDONLY);if(fd<0)return NULL;
 if(fstat(fd,&after)||before.st_ino!=after.st_ino||before.st_dev!=after.st_dev){close(fd);return NULL;}
 while(pos<64){n=read(fd,seed+pos,64-pos);if(n<=0)break;pos+=(size_t)n;}close(fd);
 if(pos!=64||unlink(path)){while(pos)wipe[--pos]=0;return NULL;}
 lib=dlopen(library,RTLD_NOW|RTLD_LOCAL);if(!lib)goto failed;
 sym=dlsym(lib,"RAND_seed");if(sizeof(seed_fn)!=sizeof(sym)||!sym)goto failed;memcpy(&seed_fn,&sym,sizeof(seed_fn));
 sym=dlsym(lib,"RAND_status");if(sizeof(ready_fn)!=sizeof(sym)||!sym)goto failed;memcpy(&ready_fn,&sym,sizeof(ready_fn));
 seed_fn(seed,64);while(pos)wipe[--pos]=0;if(ready_fn()!=1)goto failed;
 fputs("test_entropy=one_use_external_only production_entropy=unverified\n",stderr);return lib;
failed:while(pos)wipe[--pos]=0;if(lib)dlclose(lib);return NULL;
}
#endif
static int offline_session(int argc,char **argv) {
 struct cp_airplay_config c;struct mmi_video_output output;struct mmi_receiver_session *session=NULL;
 struct cp_wired *w=NULL;struct experiment e;FILE *f;unsigned char head[4],*data=NULL;
 unsigned i;size_t n;int rc=0,video_done=0;uint64_t now=10;char result[128];
#ifndef _WIN32
 long gf_pid=0;const char *seed_path=NULL;void *seed_library=NULL;int arg,listen_mode=!strcmp(argv[1],"--offline-listen");
#endif
#ifdef _WIN32
 WSADATA ws;if(WSAStartup(MAKEWORD(2,2),&ws))return 70;
 _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
 memset(&e,0,sizeof(e));memset(&c,0,sizeof(c));
 if(argc<6||(strcmp(argv[5],"synthetic-aa05")&&strcmp(argv[5],"unauthorized")))return 64;
#ifndef _WIN32
 for(arg=6;arg<argc;arg++){
  if(!strcmp(argv[arg],"--gf-pid")&&arg+1<argc){char *end;gf_pid=strtol(argv[++arg],&end,10);if(*end||gf_pid<2||gf_pid>100000000)return 64;}
  else if(!strcmp(argv[arg],"--test-entropy")&&arg+1<argc)seed_path=argv[++arg];
  else return 64;
 }
 if(strncmp(argv[4],"/fs/tmpfs/mmi-session-",22)||strstr(argv[4],"/../"))return 64;
 alarm(20);
 if(listen_mode&&experiment_listener())return 68;
#else
 if(argc!=6)return 64;
#endif
 f=fopen(argv[3],"rb");if(!f)return 66;
 n=fread(e.public_key,1,32,f);i=(unsigned)fgetc(f);fclose(f);if(n!=32||i!=(unsigned)EOF)return 66;
#ifndef _WIN32
 if(!gf_pid)
#endif
 {
#ifdef _WIN32
  e.output=fopen(argv[4],"wb");
#else
  int output_fd=open(argv[4],O_WRONLY|O_CREAT|O_EXCL,0600);
  if(output_fd<0)return 67;e.output=fdopen(output_fd,"wb");if(!e.output)close(output_fd);
#endif
  if(!e.output)return 67;
 }
 for(i=0;i<32;i++)c.seed[i]=(unsigned char)i;
 c.identifier=(const unsigned char *)"MMI3G-TEST-ACCESSORY";c.identifier_length=20;c.crypto_library=argv[2];
 c.context=&e;c.send=packet;c.info=session_info;c.close=backend_closed;
 c.store.context=&e;c.store.lookup=lookup_peer;c.store.save=refuse_save;
 c.identity.certificate=test_certificate;c.identity.sign_digest=test_signature;
 output.context=&e;output.open=output_open;output.picture=output_picture;output.close=output_close;
#ifndef _WIN32
 if(gf_pid&&mmi_gf_stream_output(gf_pid,&output)){rc=2;goto done;}
 if(seed_path){seed_library=seed_experiment(argv[2],seed_path);if(!seed_library){rc=10;goto done;}}
#endif
 w=test_wired(!strcmp(argv[5],"synthetic-aa05"));if(!w){rc=2;goto done;}
#ifdef _WIN32
 session=mmi_receiver_create(&c,w,&output,"127.0.0.1","127.0.0.1",now);
#else
 session=mmi_receiver_create(&c,w,&output,listen_mode?"172.16.42.1":"127.0.0.1",listen_mode?"172.16.42.2":"127.0.0.1",now);
#endif
 if(!session){rc=2;goto done;}
 data=malloc(262144);if(!data){rc=2;goto done;}
 while((n=fread(head,1,4,stdin))==4){
  n=((size_t)head[0]<<24)|((size_t)head[1]<<16)|((size_t)head[2]<<8)|head[3];
  if(!n||n>262144||fread(data,1,n,stdin)!=n){rc=3;break;}
  if(n==8&&!memcmp(data,"MMI_PUMP",8)){
   int step=0;uint64_t clock_start=experiment_clock(),base=now,elapsed;
   for(i=0;i<20000&&!step;i++){
    elapsed=experiment_clock()-clock_start;if(elapsed>=11000)break;
#ifndef _WIN32
    if(gf_pid&&mmi_gf_stream_expired()){mmi_receiver_eof(session);step=-1;break;}
#endif
    now=base+elapsed;step=mmi_receiver_step(session,now);if(!step)pause_one_ms();
   }
   video_done=step==1;
   snprintf(result,sizeof(result),"VIDEO_RESULT=%d frames=%lu",step,(unsigned long)mmi_receiver_frames(session));
   if(packet(NULL,(const unsigned char *)result,strlen(result))||step!=1){rc=3;break;}
  }else if(n==10&&!memcmp(data,"MMI_REVOKE",10)){
   cp_wired_close(w);
   if(mmi_receiver_step(session,++now)<0){rc=3;break;}
  }else if(mmi_receiver_control(session,data,n,++now)){rc=3;break;}
 }
 if(!rc&&(n||ferror(stdin)||mmi_receiver_eof(session)))rc=3;
done:
#ifndef _WIN32
 if(gf_pid&&session)e.frames=(unsigned)mmi_receiver_frames(session);
#endif
 mmi_receiver_destroy(session);cp_wired_destroy(w);free(data);
#ifndef _WIN32
 if(seed_library)dlclose(seed_library);
 if(gf_pid&&mmi_gf_stream_cleanup_result())rc=2;
 alarm(0);
#endif
 if(e.output&&fclose(e.output))rc=2;
 fprintf(stderr,"offline_session=1 synthetic_wired_peer=1 real_phone=0 result=%d video_completed=%d frames=%u opens=%u closes=%u backend_closes=%u decoder_heap=%lu\n",rc,video_done,e.frames,e.opens,e.closes,e.backend_closes,(unsigned long)cp_h264_memory_current());
 if(e.opens!=e.closes||e.backend_closes>1||cp_h264_memory_current())rc=2;
#ifdef _WIN32
 WSACleanup();
#endif
 return rc;
}
int main(int argc,char **argv) {
 if(argc>1&&!strcmp(argv[1],"--offline-session"))return offline_session(argc,argv);
#ifndef _WIN32
 if(argc>1&&!strcmp(argv[1],"--offline-listen"))return offline_session(argc,argv);
#endif
 if(argc>1&&!strcmp(argv[1],"--version")){puts("MMI_CARPLAY_EXPERIMENTAL_0.6 real_phone_session_unverified");return 0;}
#ifdef MMI_HOST_SESSION_TOOL
 if(argc==2&&!strcmp(argv[1],"--self-test"))return cp_selftest()?2:0;
 fputs("Use --offline-session CRYPTO_LIBRARY CONTROLLER_PUBLIC_KEY OUTPUT synthetic-aa05|unauthorized\n",stderr);return 64;
#else
 if(argc>1&&!strcmp(argv[1],"--help")){
  puts("MMI CarPlay Experimental 0.6: runnable USB/crypto diagnostics and integrated offline media session.");
  puts("--offline-session is SYNTHETIC, loopback only; it never authenticates a real iPhone.");
  puts("QNX experiment options: --gf-pid FRESH_PID --test-entropy ONE_USE_RAM_FILE. Display backend is a new unverified adapter.");
 }
 return mmi_legacy_main(argc,argv);
#endif
}
