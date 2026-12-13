/* Host scripted responses test protocol bytes, not a claim of phone acceptance. */
#include "../include/cp_lockdown.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
struct test { unsigned char *input;size_t length,offset;FILE *output;uint64_t clock;unsigned closed; };
static struct test *current;static int connect_allowed;
static ptrdiff_t rd(void *p,uint8_t *data,size_t n,uint32_t timeout)
{ struct test *t=p;assert(timeout);++t->clock;if (t->offset==t->length) return 0;if (n>17) n=17;if (n>t->length-t->offset) n=t->length-t->offset;memcpy(data,t->input+t->offset,n);t->offset+=n;return n; }
static ptrdiff_t wr(void *p,const uint8_t *data,size_t n,uint32_t timeout)
{ struct test *t=p;assert(timeout);++t->clock;if (n>11) n=11;assert(fwrite(data,1,n,t->output)==n);return n; }
static uint64_t now(void *p) { return ((struct test *)p)->clock; }
static void close_stream(void *p) { ++((struct test *)p)->closed; }
int cp_phone_connect(struct cp_phone *p,uint16_t port,uint32_t timeout,mmi_ld_stream *stream)
{ (void)p;assert(port==62078 && timeout);if(!connect_allowed)return -1;
 memset(stream,0,sizeof *stream);stream->context=current;stream->read=rd;stream->write=wr;stream->now_ms=now;stream->close=close_stream;return 0; }
static unsigned char *file(const char *path,size_t *n)
{ FILE *f=fopen(path,"rb");unsigned char *p=malloc(131073);assert(f && p);*n=fread(p,1,131073,f);fclose(f);assert(*n<=131072);return p; }
int main(int argc,char **argv)
{
    struct test t;struct cp_plist *pair=malloc(sizeof(*pair)),*response=malloc(sizeof(*response));mmi_ld_stream stream;mmi_ld_channel channel;
    unsigned char *bytes;size_t n;int rc;char error[160];
    assert(argc==6 && pair && response);memset(&t,0,sizeof(t));t.clock=1;t.input=file(argv[1],&t.length);t.output=fopen(argv[2],"wb");assert(t.output);
    bytes=file(argv[3],&n);assert(!cp_plist_parse(pair,bytes,n));free(bytes);
    memset(&stream,0,sizeof(stream));stream.context=&t;stream.read=rd;stream.write=wr;stream.now_ms=now;stream.close=close_stream;assert(!mmi_ld_init(&channel,&stream,131072));
    if (!strcmp(argv[4],"pair")) rc=cp_ld_pair(&channel,pair,response,30000);
    else if(!strcmp(argv[4],"product")){char model[33];rc=cp_ld_product_type(&channel,model,5000);if(!rc)assert(!strcmp(model,"iPhone14,5"));else assert(!model[0]);}
    else if(!strcmp(argv[4],"check")||!strcmp(argv[4],"enroll")){current=&t;connect_allowed=1;rc=cp_phone_pair_check((struct cp_phone *)1,pair,!strcmp(argv[4],"enroll"));connect_allowed=0;}
    else rc=cp_ld_get_value(&channel,"DevicePublicKey",response,30000);
    assert(rc==atoi(argv[5]));mmi_ld_close(&channel);assert(t.closed==((!strcmp(argv[4],"check")||!strcmp(argv[4],"enroll"))?2u:1u));fclose(t.output);
    /* A failed service connect must not invoke an uninitialized close callback. */
    assert(cp_carkit_open((struct cp_phone *)1,pair,NULL,NULL,&stream,error,sizeof(error))<0);
    memset(pair,0,sizeof(*pair));memset(response,0,sizeof(*response));free(pair);free(response);free(t.input);return 0;
}
