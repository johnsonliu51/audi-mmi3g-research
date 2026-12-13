/* Narrow native fsync/sync companion for the configuration transaction. */
#define _QNX_SOURCE 1
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int identity(void) {
 struct utsname u;char t[96];FILE *f;
 if(geteuid()!=0||uname(&u)||strcmp(u.sysname,"QNX")||strcmp(u.machine,"HB_SH7785"))return -1;
 f=fopen("/dev/shmem/sw_trainname.txt","r");if(!f)return -1;
 if(!fgets(t,sizeof t,f)){fclose(f);return -1;}fclose(f);t[strcspn(t,"\r\n")]=0;
 return strcmp(t,"HN+_CN_AU3G_K0742");
}
int main(int argc,char **argv) {
 struct stat a,b;char copy[1024],parent[1024],*slash;int fd,rc;
 alarm(15);if(argc!=2||identity())return 64;
 if(!strcmp(argv[1],"--sync")){sync();puts("CONFIG_SYNC_OK");return 0;}
 if(strlen(argv[1])>=sizeof copy||strstr(argv[1],"..")||strstr(argv[1],"//"))return 64;
 if(strcmp(argv[1],"/mnt/efs-system/etc/umass-enum.cfg")&&
    strncmp(argv[1],"/mnt/efs-system/etc/.mmi-carplay-",strlen("/mnt/efs-system/etc/.mmi-carplay-"))&&
    strncmp(argv[1],"/mnt/efs-persist/mmi-carplay-config/",strlen("/mnt/efs-persist/mmi-carplay-config/")))return 64;
 strcpy(copy,argv[1]);slash=strrchr(copy,'/');if(!slash)return 64;*slash=0;
 if(!realpath(copy,parent)||strcmp(parent,copy))return 65;
 if(lstat(argv[1],&a)||!S_ISREG(a.st_mode)||a.st_uid!=0)return 65;
 fd=open(argv[1],O_RDWR);if(fd<0)return 66;
 if(fstat(fd,&b)||a.st_ino!=b.st_ino||a.st_dev!=b.st_dev||!S_ISREG(b.st_mode)){close(fd);return 67;}
 rc=fsync(fd);close(fd);if(rc){perror("fsync");return 68;}
 sync();puts("CONFIG_FSYNC_OK");return 0;
}
