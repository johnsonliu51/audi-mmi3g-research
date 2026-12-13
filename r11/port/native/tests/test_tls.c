/* Synthetic in-process peer transport via a framed parent pipe, no real phone. */
#include "../include/cp_tls.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <fcntl.h>
#include <io.h>
#include <windows.h>
static unsigned closed,application,writes,inject;
static void header(unsigned n) { unsigned char b[4];b[0]=(unsigned char)(n>>24);b[1]=(unsigned char)(n>>16);b[2]=(unsigned char)(n>>8);b[3]=(unsigned char)n;assert(fwrite(b,1,4,stdout)==4); }
static unsigned receive_header(void) { unsigned char b[4];assert(fread(b,1,4,stdin)==4);return ((unsigned)b[0]<<24)|((unsigned)b[1]<<16)|((unsigned)b[2]<<8)|b[3]; }
static ptrdiff_t rd(void *p,uint8_t *b,size_t n,uint32_t timeout)
{ unsigned size;(void)p;assert(timeout);header(0);fflush(stdout);size=receive_header();if (size==0xffffffffu) return -2;if (!size) return 0;assert(size<=n);assert(fread(b,1,size,stdin)==size);return size; }
static ptrdiff_t wr(void *p,const uint8_t *b,size_t n,uint32_t timeout)
{ (void)p;assert(timeout && n<65536);
 if(application && inject) { ++writes;if(writes%3==2)return -2;if(n>3)n=3; }
 header((unsigned)n);assert(fwrite(b,1,n,stdout)==n);fflush(stdout);return n; }
static uint64_t clock_ms(void *p) { (void)p;return GetTickCount(); }
static void cl(void *p) { (void)p;++closed; }
static unsigned char *file(const char *name,size_t *n)
{ FILE *f=fopen(name,"rb");unsigned char *p=malloc(16385);assert(f && p);*n=fread(p,1,16385,f);fclose(f);assert(*n && *n<=16384);return p; }
int main(int argc,char **argv)
{
    mmi_ld_stream lower,secure;struct cp_tls *tls;unsigned char *key,*cert,b[16];size_t kn,cn;char error[160];ptrdiff_t n;
    assert(argc==6);inject=(unsigned)atoi(argv[5]);_setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
    memset(&lower,0,sizeof(lower));lower.read=rd;lower.write=wr;lower.now_ms=clock_ms;lower.close=cl;
    key=file(argv[1],&kn);cert=file(argv[2],&cn);tls=cp_tls_open(&lower,key,kn,cert,cn,argv[3],argv[4],5000,error,sizeof(error));memset(key,0,kn);free(key);free(cert);
    if (!tls) { assert(closed==1);fprintf(stderr,"TLS_BLOCKED %s\n",error);return 3; }
    assert(!cp_tls_stream(tls,&secure));application=1;assert(secure.write(secure.context,(const uint8_t *)"MMI_TLS_TEST",12,5000)==12);
    {unsigned retries=0;do {n=secure.read(secure.context,b,sizeof(b),5000);assert(++retries<200);}while(n==-2);}assert(n==8 && !memcmp(b,"ACK_MMI!",8));secure.close(secure.context);assert(closed==1);fprintf(stderr,"PASS real_c_tls_handshake_and_duplex=1 real_phone=0\n");return 0;
}
