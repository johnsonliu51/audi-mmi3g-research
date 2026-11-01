/* Scripted independent controller, public deterministic TEST accessory seed. */
#include "../include/cp_pairing.h"
#include "../include/cp_control_cipher.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <io.h>
#include <fcntl.h>
struct store { unsigned char public[32];unsigned saved; };
static int lookup(void *context,const unsigned char *id,size_t n,unsigned char public[32])
{ struct store *s=context;if (n!=10 || memcmp(id,"controller",10)) return -1;memcpy(public,s->public,32);return 0; }
static int save(void *context,const unsigned char *id,size_t n,const unsigned char public[32])
{ struct store *s=context;if (n!=10 || memcmp(id,"controller",10) || memcmp(public,s->public,32)) return -1;++s->saved;return 0; }
static int packet(const unsigned char *data,size_t n)
{ unsigned char b[4];b[0]=(unsigned char)(n>>24);b[1]=(unsigned char)(n>>16);b[2]=(unsigned char)(n>>8);b[3]=(unsigned char)n;assert(fwrite(b,1,4,stdout)==4);if (n) assert(fwrite(data,1,n,stdout)==n);fflush(stdout);return 0; }
static int receive(unsigned char *data)
{ unsigned char b[4];size_t n;if (!fread(b,1,4,stdin)) return -1;n=((unsigned)b[0]<<24)|((unsigned)b[1]<<16)|((unsigned)b[2]<<8)|b[3];assert(n && n<=4096 && fread(data,1,n,stdin)==n);return (int)n; }
struct cipher_context { struct cp_control_cipher *cipher;FILE *output; };
static int encrypted(void *p,const unsigned char *data,size_t n) { struct cipher_context *c=p;return fwrite(data,1,n,c->output)==n?0:-1; }
static int decrypted(void *p,const unsigned char *data,size_t n) { struct cipher_context *c=p;return cp_control_cipher_send(c->cipher,data,n); }
int main(int argc,char **argv)
{
    unsigned char seed[32],input[4096],output[2048],keys[64];struct cp_pairing *p;struct cp_pairing_store callbacks;struct store store;size_t n;unsigned i,steps=0;int length,rc=0;FILE *f;
    assert(argc==4);
    if (!strcmp(argv[1],"cipher")) {
        struct cipher_context c;unsigned char read[32],write[32];size_t got;
        for (i=0;i<32;++i) { read[i]=(unsigned char)i;write[i]=(unsigned char)(31-i); }
        c.output=fopen(argv[3],"wb");assert(c.output);c.cipher=cp_control_cipher_create(read,write,decrypted,encrypted,&c);assert(c.cipher);f=fopen(argv[2],"rb");assert(f);
        while ((got=fread(input,1,3,f))>0) if (cp_control_cipher_feed(c.cipher,input,got)) { rc=3;break; }
        if (!rc && cp_control_cipher_eof(c.cipher)) rc=3;cp_control_cipher_destroy(c.cipher);fclose(f);fclose(c.output);return rc;
    }
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
    memset(&store,0,sizeof(store));f=fopen(argv[3],"rb");assert(f && fread(store.public,1,32,f)==32);fclose(f);
    for (i=0;i<32;++i) seed[i]=(unsigned char)i;callbacks.context=&store;callbacks.lookup=lookup;callbacks.save=save;
    p=cp_pairing_create(!strcmp(argv[1],"setup")?CP_PAIR_SETUP:CP_PAIR_VERIFY,seed,(const unsigned char *)"MMI3G-TEST-ACCESSORY",20,&callbacks,argv[2],1);assert(p);
    while (!cp_pairing_complete(p)) {
        length=receive(input);if (length<0) { rc=3;break; }memset(output,0x5a,sizeof(output));
        if (cp_pairing_handle(p,input,(size_t)length,output,sizeof(output),&n,++steps+1)) { for (i=0;i<sizeof(output);++i) assert(output[i]==0x5a);packet(NULL,0);rc=3;break; }
        packet(output,n);
    }
    if (!rc && !strcmp(argv[1],"verify")) { assert(!cp_pairing_keys(p,keys,keys+32));packet(keys,64); }
    if (!rc && !strcmp(argv[1],"setup")) assert(store.saved==1);
    fprintf(stderr,"pairing_complete=%u store_saves=%u simulated_controller_only=1\n",cp_pairing_complete(p),store.saved);cp_pairing_destroy(p);return rc;
}
