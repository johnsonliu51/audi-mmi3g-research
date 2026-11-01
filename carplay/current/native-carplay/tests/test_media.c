/* Native crypto and parsers are real; decoder callback only records bytes. */
#include "../include/cp_screen.h"
#include "../include/cp_rtsp.h"
#include "../include/cp_identity.h"
#include "../include/cp_sap.h"
#include "../include/cp_selftest.h"
#include "../include/cp_h264.h"
#include "../vendor/monocypher/monocypher-ed25519.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
struct output { FILE *f;unsigned calls,configs; };
static int configured(void *p,const mmi_avc_config *config,const unsigned char *data,size_t n)
{ struct output *o=p;assert(config->prefix_bytes==4 && config->sps_count && config->pps_count);++o->configs;assert(fwrite(data,1,n,o->f)==n);return 0; }
static int frame(void *p,const unsigned char *data,size_t n,uint64_t time)
{ struct output *o=p;(void)time;assert(o->configs);++o->calls;assert(fwrite(data,1,n,o->f)==n);return 0; }
static int rtsp(void *p,const struct cp_rtsp_request *request)
{ struct output *o=p;unsigned char *data=malloc(262144);size_t n;assert(data);assert(!cp_rtsp_response(request,200,"application/octet-stream",request->body,request->length,data,262144,&n));assert(fwrite(data,1,n,o->f)==n);free(data);++o->calls;return 0; }
static int decoded_picture(void *context,const struct cp_h264_picture *p)
{ struct output *out=context;assert(p->width==800 && p->height==480 && p->visible_width==800 && p->visible_height==480 && !p->left && !p->top && !p->error_macroblocks);++out->calls;return fwrite(p->i420,1,800*480*3/2,out->f)==800*480*3/2?0:-1; }
static unsigned char *read_file(const char *path,size_t *length)
{ FILE *f=fopen(path,"rb");unsigned char *p=malloc(4194305);assert(f && p);*length=fread(p,1,4194305,f);assert(!ferror(f) && *length<4194305);fclose(f);return p; }
int main(int argc,char **argv)
{
    struct output out;unsigned char *input,*data;size_t n,size,pos,chunk;int rc=0;
    if (argc==2 && !strcmp(argv[1],"selftest")) return cp_selftest()?3:0;
    assert(argc>=4);memset(&out,0,sizeof(out));
    if (!strcmp(argv[1],"sap")) {
        struct cp_soft_identity *identity;struct cp_identity_provider provider;char error[160];
        assert(argc==6);identity=cp_identity_open(argv[2],argv[3],error,sizeof(error));assert(identity);provider=cp_identity_provider(identity);
        input=read_file(argv[4],&n);data=malloc(32768);assert(data);memset(data,0x5a,32768);
        rc=cp_sap_respond(&provider,argv[3],input,n,data,32768,&size);
        if (!rc) { out.f=fopen(argv[5],"wb");assert(out.f && fwrite(data,1,size,out.f)==size);fclose(out.f); }
        else { size_t i;for (i=0;i<32768;++i) assert(data[i]==0x5a); }
        cp_identity_close(identity);free(input);free(data);return rc?3:0;
    }
    input=read_file(argv[2],&n);out.f=fopen(argv[3],"wb");assert(out.f);
    if (!strcmp(argv[1],"rtsp")) {
        struct cp_rtsp *p=cp_rtsp_create(rtsp,&out);assert(p);
        for (pos=0;pos<n && !rc;pos+=chunk) { chunk=pos%113+1;if (chunk>n-pos) chunk=n-pos;rc=cp_rtsp_feed(p,input+pos,chunk); }
        if (!rc) rc=cp_rtsp_eof(p);cp_rtsp_destroy(p);fprintf(stderr,"rtsp_callbacks=%u\n",out.calls);
    } else if (!strcmp(argv[1],"screen-decode")) {
        unsigned char key[32];struct cp_screen_decoder backend;struct cp_h264 *decoder;struct cp_screen *p;unsigned i;
        for (i=0;i<32;++i) key[i]=(unsigned char)i;decoder=cp_h264_create(decoded_picture,&out);assert(decoder && !cp_h264_screen_decoder(decoder,&backend));p=cp_screen_create(key,524288,&backend);assert(p);
        for (pos=0;pos<n && !rc;pos+=chunk) { chunk=pos%113+1;if (chunk>n-pos) chunk=n-pos;rc=cp_screen_feed(p,input+pos,chunk); }
        if (!rc) rc=cp_screen_eof(p);if (!rc) rc=cp_h264_flush(decoder);cp_screen_destroy(p);cp_h264_destroy(decoder);assert(!cp_h264_memory_current());fprintf(stderr,"real_cpu_decoder_frames=%u mmi_display=0\n",out.calls);
    } else if (!strcmp(argv[1],"screen")) {
        unsigned char key[32];struct cp_screen_decoder decoder;struct cp_screen *p;unsigned i;
        for (i=0;i<32;++i) key[i]=(unsigned char)i;memset(&decoder,0,sizeof(decoder));decoder.context=&out;decoder.configure=configured;decoder.frame=frame;
        p=cp_screen_create(key,524288,&decoder);assert(p);
        for (pos=0;pos<n && !rc;pos+=chunk) { chunk=pos%113+1;if (chunk>n-pos) chunk=n-pos;rc=cp_screen_feed(p,input+pos,chunk); }
        if (!rc) rc=cp_screen_eof(p);assert(cp_screen_frames(p)==out.calls);cp_screen_destroy(p);fprintf(stderr,"screen_configs=%u frames=%u decoder_executed=0\n",out.configs,out.calls);
    } else if (!strcmp(argv[1],"primitive")) {
        unsigned char secret[64],public[32],signature[64],seed[32],hkdf[32];unsigned i;for (i=0;i<32;++i) seed[i]=(unsigned char)i;
        crypto_ed25519_key_pair(secret,public,seed);crypto_ed25519_sign(signature,secret,input,n);assert(!crypto_ed25519_check(signature,public,input,n));
        crypto_sha512_hkdf(hkdf,32,(const unsigned char *)"ikm",3,(const unsigned char *)"salt",4,(const unsigned char *)"info",4);
        assert(fwrite(public,1,32,out.f)==32 && fwrite(signature,1,64,out.f)==64 && fwrite(hkdf,1,32,out.f)==32);crypto_wipe(secret,64);
    } else assert(0);
    fclose(out.f);free(input);return rc?3:0;
}
