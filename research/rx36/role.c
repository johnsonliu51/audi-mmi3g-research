#define _QNX_SOURCE 1
/* RX36 read-only board survey. No USB traffic, serial numbers or pairing. */
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#include <dirent.h>
#include <errno.h>
#include <string.h>
#ifndef MOCK
#include <hw/pci.h>
#else
#include "mock.h"
#endif
static void inventory(const char *path){
 DIR *d=opendir(path);
 struct dirent *e;
 unsigned n=0,host=0,device=0,otg=0;
 int complete=0;
 if(!d){printf("path=%s unavailable=1\n",path);return;}
 while(n++<4096){
  const char *s;
  errno=0;e=readdir(d);
  if(!e){complete=!errno;break;}
  s=e->d_name;
  if(!strcmp(s,"io-usb")||!strncmp(s,"devu-ehci.",10)||!strncmp(s,"devu-ohci.",10)||!strncmp(s,"devu-hcd-",9))host++;
  if(!strcmp(s,"io-usb-dcd")||!strncmp(s,"devu-dcd-",9)||!strncmp(s,"devu-usbser-",12))device++;
  if(!strcmp(s,"io-usb-otg")||!strncmp(s,"devu-otg-",9))otg++;
 }
 closedir(d);
 printf("path=%s host_names=%u device_names=%u otg_names=%u complete=%d\n",path,host,device,otg,complete);
}
int main(void){
 static const char *paths[]={"/dev","/sbin","/usr/sbin","/lib/dll","/usr/lib","/proc/boot","/mnt/efs-system/lib/dll"};
 static const unsigned interfaces[]={0,0x10,0x20,0x30,0x80,0xfe};
 unsigned i,j,n=0,errors=0;
 int fd;
 puts("RX36 survey=1 mode=read_only role_swap=untested pairing=none");
 for(i=0;i<sizeof paths/sizeof paths[0];i++)inventory(paths[i]);
 fd=pci_attach(0);
 if(fd<0){puts("pci=unavailable capability=unknown");return 2;}
 for(i=0;i<sizeof interfaces/sizeof interfaces[0];i++){
  unsigned long cls=0x0c0300UL+interfaces[i];
  for(j=0;j<16;j++){
   unsigned bus,df;
   uint32_t id=0,rev=0;
   int r=pci_find_class(cls,j,&bus,&df);
   if(r==PCI_DEVICE_NOT_FOUND)break;
   if(r!=PCI_SUCCESS){printf("class=%06lx lookup_error=%d\n",cls,r);errors++;break;}
   if(pci_read_config32(bus,df,0,1,&id)!=PCI_SUCCESS||
      pci_read_config32(bus,df,8,1,&rev)!=PCI_SUCCESS||
      (rev>>8)!=cls||!(id&65535)||(id&65535)==65535){
    printf("class=%06lx unavailable_or_mismatch=1\n",cls);errors++;continue;
   }
   printf("usb_controller class=%06lx vendor=%04x model=%04x revision=%02x\n",
    cls,(unsigned)(id&65535),(unsigned)(id>>16),(unsigned)(rev&255));n++;
  }
  if(j==16){puts("index_limit=1");errors++;}
 }
 pci_detach(fd);
 printf("controllers=%u errors=%u role_swap=untested capability=unknown\n",n,errors);
 return errors||!n?3:0;
}
