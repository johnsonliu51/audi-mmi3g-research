/* SPDX-License-Identifier: GPL-3.0-only. Inventory names only. */
#ifndef MMI_AMI_INVENTORY_H
#define MMI_AMI_INVENTORY_H
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <ctype.h>
static int ami_candidate(const char *name)
{
 char lower[256];
 size_t i, n=strlen(name);
 if(n>=sizeof lower)return 0;
 for(i=0;i<=n;i++)lower[i]=(char)tolower((unsigned char)name[i]);
 return strstr(lower,"i2c")||strstr(lower,"ipod")||strstr(lower,"mfi")||
        strstr(lower,"iap")||strstr(lower,"auth")||!strcmp(lower,"acp")||
        !strcmp(lower,"acpd")||!strcmp(lower,"serfpga3");
}
static void ami_inventory(void)
{
 const char *dirs[]={"/dev","/lib/dll","/usr/lib","/sbin","/etc"};
 unsigned i;
 struct stat info;
 puts("ami_inventory mode=names_only");
 for(i=0;i<sizeof dirs/sizeof dirs[0];i++){
  DIR *dir=opendir(dirs[i]);
  struct dirent *entry;
  unsigned hits=0,seen=0;
  int err=0;
  if(!dir){printf("ami_dir path=%s open_error=%d\n",dirs[i],errno);continue;}
  while(seen<2048){
   errno=0;
   entry=readdir(dir);
   if(!entry){err=errno;break;}
   seen++;
   if(!ami_candidate(entry->d_name))continue;
   printf("ami_candidate path=%s/%s\n",dirs[i],entry->d_name);
   hits++;
  }
  closedir(dir);
  printf("ami_dir path=%s matches=%u limit_hit=%d read_error=%d\n",
         dirs[i],hits,seen==2048,err);
 }
 if(stat("/dev/serfpga3",&info)==0)puts("ami_stock_transport path=/dev/serfpga3 present=1");
 else printf("ami_stock_transport path=/dev/serfpga3 stat_error=%d\n",errno);
 puts("ami_inventory_end=1");
}
#endif
