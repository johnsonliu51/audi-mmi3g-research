/* Read-only capacity and volume check for this project's app directory. */
#define _QNX_SOURCE 1
#include <stdio.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
int main(void) {
    const char *app = "/HBpersistence/mmi-carplay-lab/menu-r7d";
    struct stat a,b,c;
    struct statvfs fs;
    unsigned long long space;
    if(stat("/HBpersistence",&a) || stat("/mnt/efs-persist",&b) ||
       lstat(app,&c) || !S_ISDIR(c.st_mode) ||
       a.st_dev!=b.st_dev || a.st_ino!=b.st_ino || c.st_dev!=a.st_dev) {
        puts("r11_volume=unexpected");return 71;
    }
    if(statvfs(app,&fs) || !fs.f_frsize) {
        puts("r11_space=unknown");return 72;
    }
    if((fs.f_flag & ST_RDONLY) || access(app,W_OK)) {
        puts("r11_volume=read_only");return 72;
    }
    space=(unsigned long long)fs.f_bavail * fs.f_frsize;
    printf("r11_volume=app available_kib=%lu\n",(unsigned long)(space/1024));
    if(space<4UL*1024UL*1024UL){puts("r11_space=low");return 72;}
    return 0;
}
