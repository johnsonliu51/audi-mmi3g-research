/* SPDX-License-Identifier: GPL-3.0-only. Isolated socket adapter. */
#define _POSIX_C_SOURCE 200112L
#include "video_tcp.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
typedef SOCKET mmi_socket;
#define BAD_SOCKET INVALID_SOCKET
#define socket_close closesocket
static int nonblocking(mmi_socket s){u_long one=1;return ioctlsocket(s,FIONBIO,&one);}
static int again(void){int e=WSAGetLastError();return e==WSAEWOULDBLOCK||e==WSAEINTR;}
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
typedef int mmi_socket;
#define BAD_SOCKET (-1)
#define socket_close close
static int nonblocking(mmi_socket s){int f=fcntl(s,F_GETFL,0);return f<0?-1:fcntl(s,F_SETFL,f|O_NONBLOCK);}
static int again(void){return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR;}
#endif
struct mmi_video_tcp {
 struct mmi_video_session *session;struct sockaddr_in local;
 unsigned long peer;mmi_socket listener,client;
 uint64_t last,previous;unsigned port;int attempted,recording,closed,result;
};
static int address(const char *text,unsigned long *out) {
 unsigned long a;if(!text||!*text)return -1;a=inet_addr(text);
 if(a==INADDR_NONE||a==INADDR_ANY||((ntohl(a)>>24)>=224))return -1;
 *out=a;return 0;
}
void mmi_video_tcp_close(struct mmi_video_tcp *e) {
 if(!e||e->closed)return;e->closed=1;
 if(e->client!=BAD_SOCKET){socket_close(e->client);e->client=BAD_SOCKET;}
 if(e->listener!=BAD_SOCKET){socket_close(e->listener);e->listener=BAD_SOCKET;}
 e->port=0;mmi_video_abort(e->session);
}
static int fail(struct mmi_video_tcp *e){if(e){e->result=-1;mmi_video_tcp_close(e);}return -1;}
struct mmi_video_tcp *mmi_video_tcp_create(struct mmi_video_session *s,const char *local,const char *peer) {
 struct mmi_video_tcp *e;unsigned long a,b;if(!s||address(local,&a)||address(peer,&b))return NULL;
 e=calloc(1,sizeof(*e));if(!e)return NULL;e->session=s;e->peer=b;
 e->local.sin_family=AF_INET;e->local.sin_addr.s_addr=a;e->local.sin_port=0;
 e->client=e->listener=BAD_SOCKET;return e;
}
unsigned mmi_video_tcp_setup(struct mmi_video_tcp *e,uint64_t id,uint64_t now) {
#ifdef _WIN32
 int length;
#else
 socklen_t length;
#endif
 struct sockaddr_in bound;
 if(!e||e->closed)return 0;if(e->attempted){fail(e);return 0;}
 e->attempted=1;e->last=e->previous=now;
 /* This performs real Pair-Verify/AA05/key checks in the session layer. */
 if(mmi_video_start(e->session,id)){fail(e);return 0;}
 e->listener=socket(AF_INET,SOCK_STREAM,0);
 if(e->listener==BAD_SOCKET||nonblocking(e->listener)||
    bind(e->listener,(struct sockaddr *)&e->local,sizeof(e->local))||listen(e->listener,1)){fail(e);return 0;}
 memset(&bound,0,sizeof(bound));length=sizeof(bound);
 if(getsockname(e->listener,(struct sockaddr *)&bound,&length)||length!=sizeof(bound)||
    bound.sin_family!=AF_INET||bound.sin_addr.s_addr!=e->local.sin_addr.s_addr||!bound.sin_port){fail(e);return 0;}
 e->port=ntohs(bound.sin_port);return e->port;
}
int mmi_video_tcp_record(struct mmi_video_tcp *e) {
 if(!e||e->closed||!e->port)return -1;
 if(e->recording)return 0;
 if(mmi_video_record(e->session))return fail(e);e->recording=1;return 0;
}
int mmi_video_tcp_step(struct mmi_video_tcp *e,uint64_t now) {
 unsigned char buffer[16384];int n;
 if(!e)return -1;if(e->closed)return e->result?e->result:-1;
 if(!e->port||now<e->previous||now-e->last>=10000)return fail(e);e->previous=now;
 if(e->client==BAD_SOCKET){
  struct sockaddr_in peer;
#ifdef _WIN32
  int size=sizeof(peer);
#else
  socklen_t size=sizeof(peer);
#endif
  e->client=accept(e->listener,(struct sockaddr *)&peer,&size);
  if(e->client==BAD_SOCKET)return again()?0:fail(e);
  if(size!=sizeof(peer)||peer.sin_family!=AF_INET||peer.sin_addr.s_addr!=e->peer||nonblocking(e->client))return fail(e);
  socket_close(e->listener);e->listener=BAD_SOCKET;e->last=now;
 }
 if(!e->recording)return 0;
 n=recv(e->client,(char *)buffer,sizeof(buffer),0);
 if(n<0)return again()?0:fail(e);
 if(!n){if(mmi_video_eof(e->session)||!mmi_video_frames(e->session))return fail(e);e->result=1;mmi_video_tcp_close(e);return 1;}
 e->last=now;if(mmi_video_feed(e->session,buffer,(size_t)n))return fail(e);return 0;
}
void mmi_video_tcp_destroy(struct mmi_video_tcp *e){if(e){mmi_video_tcp_close(e);free(e);}}
