/* SPDX-License-Identifier: GPL-3.0-only
 * Check the writable application volume, without changing it. */
#define _QNX_SOURCE 1
#include <stdio.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <string.h>
#include <unistd.h>
#define APP "/HBpersistence/mmi-carplay-lab/menu-r7d"
#define KIB 1024ULL
static unsigned long long rounded(unsigned long long bytes,unsigned long block)
{
    return ((bytes+block-1)/block)*block;
}
static unsigned long long required(const char *mode,unsigned long block)
{
    /* The previous executable stays live during staging. Credit its
     * space only after both verified replacements have been synced.
     * Keep 64 KiB + 8 blocks for metadata throughout. */
    unsigned long long temporary=1280*KIB+64*KIB+8ULL*block;
    unsigned long long steady=1536*KIB+64*KIB+8ULL*block;
    unsigned long long old=rounded(465108,block)+rounded(214,block);
    unsigned long long next=rounded(461524,block)+rounded(214,block);
    unsigned long long staging=old>next?old:next;
    if(!strcmp(mode,"inspect")) return 0;
    if(!strcmp(mode,"install")||!strcmp(mode,"stage")||!strcmp(mode,"restore"))
        return temporary+staging;
    if(!strcmp(mode,"commit")) return temporary+staging-next;
    if(!strcmp(mode,"revert")) return temporary+staging-old;
    if(!strcmp(mode,"final")) return steady;
    return 0;
}
#ifndef SPACE_TEST
int main(int argc,char **argv)
{
    struct stat a,b,c,d;
    struct statvfs fs;
    unsigned long long available,need;
    unsigned long unit;
    if(argc!=1 && argc!=2)return 64;
    if(stat("/HBpersistence",&a)||stat("/mnt/efs-persist",&b)||
       lstat(APP,&c)||!S_ISDIR(c.st_mode)||a.st_dev!=b.st_dev||a.st_ino!=b.st_ino||
       c.st_dev!=a.st_dev||lstat(APP "/receiver",&d)||!S_ISDIR(d.st_mode)||d.st_dev!=a.st_dev){
        puts("r11_volume=unexpected");return 71;
    }
    if(statvfs(APP,&fs)||!fs.f_frsize||!fs.f_bsize||fs.f_bavail>fs.f_blocks){
        puts("r11_space=unknown");return 72;
    }
    if((fs.f_flag&ST_RDONLY)||access(APP,W_OK)||access(APP "/receiver",W_OK)){
        puts("r11_volume=read_only");return 72;
    }
    unit=fs.f_bsize>fs.f_frsize?fs.f_bsize:fs.f_frsize;
    if(unit>1048576UL)return 72;
    if((unsigned long long)fs.f_bavail>(~0ULL)/fs.f_frsize)return 72;
    available=(unsigned long long)fs.f_bavail*fs.f_frsize;
    need=argc==1?4096*KIB:required(argv[1],unit);
    if(!need && (argc!=2||strcmp(argv[1],"inspect")))return 64;
    printf("r11_space_phase=%s available_bytes=%llu required_bytes=%llu\n",argc==2?argv[1]:"default",available,need);
    printf("r11_volume=app available_kib=%lu required_kib=%lu unit=%lu\n",
           (unsigned long)(available/KIB),(unsigned long)((need+KIB-1)/KIB),unit);
    if(available<need){puts("r11_space=low");return 72;}
    return 0;
}
#else
#include <assert.h>
int main(void) {
    unsigned long b;
    assert(required("install",1)==1344*KIB+8+465108+214);
    assert(required("install",1)<=1985*KIB);
    assert(required("install",4096)<=1985*KIB);
    assert(required("final",1)==1600*KIB+8);
    for(b=1;b<=65536;b*=2){
        unsigned long long n=required("install",b);
        assert(n==required("stage",b)&&n==required("restore",b));
        assert(n-rounded(461524,b)-rounded(214,b)==required("commit",b));
        assert(n-rounded(465108,b)-rounded(214,b)==required("revert",b));
        assert(required("commit",b)>=1344*KIB+8*b);
        assert(required("revert",b)>=1344*KIB+8*b);
        assert(required("final",b)>=1600*KIB+8*b);
        assert(required("commit",b)+rounded(465108,b)>=required("final",b));
        assert(required("revert",b)+rounded(461524,b)>=required("final",b));
        printf("block=%lu install=%llu commit=%llu final=%llu restore=%llu\\n",b,(n+1023)/1024,(required("commit",b)+1023)/1024,(required("final",b)+1023)/1024,(required("restore",b)+1023)/1024);
    }
    return 0;
}
#endif
