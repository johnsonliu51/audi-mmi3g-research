/* Read-only capability inventory; owns and closes loopback sockets only. */
#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <netinet/in.h>
#include <dlfcn.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
int main(void) {
 struct utsname u;FILE *f;char train[96];void *lib,*sym;struct stat st;int family,fd,rc,saved;
 int (*make_socket)(int,int,int);int (*bind_socket)(int,const struct sockaddr *,socklen_t);
 int (*listen_socket)(int,int);const char *scope=getenv("SOCK");
 const char *paths[]={"/dev/tun","/dev/tun0","/dev/tap0","/sbin/io-pkt-v6-hc","/mnt/ifs-root/sbin/io-pkt-v6-hc"};unsigned i;
 alarm(8);setvbuf(stdout,NULL,_IOLBF,0);
 if(uname(&u)||strcmp(u.sysname,"QNX")||strcmp(u.machine,"HB_SH7785"))return 65;
 f=fopen("/dev/shmem/sw_trainname.txt","r");if(!f)return 65;
 if(!fgets(train,sizeof(train),f)){fclose(f);return 65;}fclose(f);train[strcspn(train,"\r\n")]=0;
 if(strcmp(train,"HN+_CN_AU3G_K0742"))return 65;
 lib=dlopen("libsocket.so.2",RTLD_NOW|RTLD_LOCAL);if(!lib){puts("state=blocked_libsocket_load");return 10;}
#define FN(target,name) do{sym=dlsym(lib,name);if(!sym||sizeof(target)!=sizeof(sym)){dlclose(lib);return 10;}memcpy(&target,&sym,sizeof(target));}while(0)
 FN(make_socket,"socket");FN(bind_socket,"bind");FN(listen_socket,"listen");
#undef FN
 printf("socket_namespace=%s\n",scope?scope:"default");
 for(family=0;family<2;family++){
  fd=make_socket(family?AF_INET6:AF_INET,SOCK_STREAM,0);saved=errno;
  printf("family=%s socket_available=%u errno=%d\n",family?"IPv6":"IPv4",fd>=0,fd<0?saved:0);
  if(fd<0)continue;
  if(family){struct sockaddr_in6 a;memset(&a,0,sizeof(a));a.sin6_family=AF_INET6;a.sin6_addr.s6_addr[15]=1;rc=bind_socket(fd,(struct sockaddr *)&a,sizeof(a));}
  else {struct sockaddr_in a;unsigned char *bytes;memset(&a,0,sizeof(a));a.sin_family=AF_INET;bytes=(unsigned char *)&a.sin_addr.s_addr;bytes[0]=127;bytes[3]=1;rc=bind_socket(fd,(struct sockaddr *)&a,sizeof(a));}
  saved=errno;printf("family=%s loopback_bind=%u errno=%d\n",family?"IPv6":"IPv4",rc==0,rc?saved:0);
  if(!rc){rc=listen_socket(fd,1);saved=errno;printf("family=%s loopback_listen=%u errno=%d\n",family?"IPv6":"IPv4",rc==0,rc?saved:0);}
  close(fd);
 }
 for(i=0;i<sizeof(paths)/sizeof(paths[0]);i++)printf("path=%s exists=%u\n",paths[i],lstat(paths[i],&st)==0);
 dlclose(lib);puts("NETWORK_CAPABILITY_COMPLETE external_packets=0 stack_changes=0 usb_changes=0");alarm(0);return 0;
}
