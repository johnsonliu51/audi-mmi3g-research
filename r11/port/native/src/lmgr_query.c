/* SPDX-License-Identifier: GPL-3.0-only. Independently implemented from K0742
 * dispatch 0x595a and handler 0x5110; see LMGR-K0742-AUDIT-20261030.md. */
#define _POSIX_C_SOURCE 200112L
#include "../include/cp_lmgr_query.h"
#include <sys/neutrino.h>
#include <devctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <sys/stat.h>
static uint32_t byte(uint32_t crc,unsigned char b)
{ unsigned i;crc^=(uint32_t)b<<24;for (i=0;i<8;++i) crc=(crc<<1)^((crc&UINT32_C(0x80000000))?UINT32_C(0x04c11db7):0);return crc; }
static int image_matches(void)
{
    FILE *f;struct stat st;unsigned char b[4096];size_t n,i,total=0,tail;uint32_t crc=0;
    if (stat("/usr/bin/layermanagerV2",&st) || !S_ISREG(st.st_mode) || st.st_size!=237568) return 0;
    f=fopen("/usr/bin/layermanagerV2","rb");if (!f) return 0;
    while ((n=fread(b,1,sizeof(b),f))>0) { total+=n;if (total>237568) break;for (i=0;i<n;++i) crc=byte(crc,b[i]); }
    if (ferror(f) || total!=237568) { fclose(f);return 0; }fclose(f);tail=total;while (tail) { crc=byte(crc,(unsigned char)tail);tail>>=8; }return ~crc==UINT32_C(2815813304);
}
int cp_lmgr_query(void)
{
    int fd,rc;uint64_t timeout=UINT64_C(500000000);struct { uint32_t data[3],guard; } result;
    if (!image_matches()) { puts("display_query=blocked_unrecognized_layer_manager_image");return 10; }
    result.data[0]=result.data[1]=result.data[2]=0;result.guard=UINT32_C(0xa55a5aa5);
    fd=open("/dev/layermanager",O_RDWR|O_NONBLOCK);if (fd<0) { puts("display_query=blocked_device_open");return 10; }
    rc=TimerTimeout(CLOCK_MONOTONIC,_NTO_TIMEOUT_SEND|_NTO_TIMEOUT_REPLY,NULL,&timeout,NULL);
    if (rc==-1) { close(fd);puts("display_query=blocked_timeout_setup");return 10; }
    rc=devctl(fd,(int)UINT32_C(0xc00c0506),result.data,12,NULL);close(fd);
    printf("display_version_query_rc=%d major=%lu minor=%lu extra=%lu guard_ok=%u\n",rc,(unsigned long)result.data[0],(unsigned long)result.data[1],(unsigned long)result.data[2],result.guard==UINT32_C(0xa55a5aa5)?1u:0u);
    puts("displayable_registered=0 layer_changed=0 framebuffer_written=0");
    return !rc && result.guard==UINT32_C(0xa55a5aa5) && result.data[0]==1 && result.data[1]==1?0:10;
}
