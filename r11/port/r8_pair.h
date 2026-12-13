/* SPDX-License-Identifier: GPL-3.0-only
 * Fresh Lockdown credentials for this USB session. No Apple desktop pairing
 * material, phone private keys, or persistent pairing files are imported. */
#ifndef MMI_R8_PAIR_H
#define MMI_R8_PAIR_H
#include "cp_lockdown.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define R8_API(F) \
 F(void *,BIO_new,(const void *)) F(const void *,BIO_s_mem,(void)) \
 F(void *,BIO_new_mem_buf,(const void *,int)) F(int,BIO_read,(void *,void *,int)) F(int,BIO_free,(void *)) \
 F(void *,PEM_read_bio_RSAPublicKey,(void *,void *,void *,void *)) \
 F(int,PEM_write_bio_X509,(void *,void *)) \
 F(int,PEM_write_bio_PrivateKey,(void *,void *,void *,void *,int,void *,void *)) \
 F(void *,BN_new,(void)) F(int,BN_set_word,(void *,unsigned long)) F(void,BN_free,(void *)) \
 F(void *,RSA_new,(void)) F(int,RSA_generate_key_ex,(void *,int,void *,void *)) \
 F(int,RSA_bits,(const void *)) F(void,RSA_free,(void *)) \
 F(void *,EVP_PKEY_new,(void)) F(int,EVP_PKEY_set1_RSA,(void *,void *)) F(void,EVP_PKEY_free,(void *)) \
 F(void *,X509_new,(void)) F(void,X509_free,(void *)) F(int,X509_set_version,(void *,long)) \
 F(void *,X509_get_serialNumber,(void *)) F(int,ASN1_INTEGER_set,(void *,long)) \
 F(void *,X509_getm_notBefore,(void *)) F(void *,X509_getm_notAfter,(void *)) \
 F(int,ASN1_TIME_set_string,(void *,const char *)) F(int,X509_set_pubkey,(void *,void *)) \
 F(int,X509_sign,(void *,void *,const void *)) F(int,X509_verify,(void *,void *)) \
 F(void *,X509V3_EXT_conf_nid,(void *,void *,int,const char *)) F(int,X509_add_ext,(void *,void *,int)) \
 F(void,X509_EXTENSION_free,(void *)) F(int,OBJ_txt2nid,(const char *)) \
 F(const void *,EVP_sha256,(void)) F(int,RAND_bytes,(unsigned char *,int)) \
 F(const void *,EVP_sha1,(void)) F(int,X509_pubkey_digest,(const void *,const void *,unsigned char *,unsigned *))
#define R8_DECLARE(t,name,args) t (*name)args;
struct r8_api {R8_API(R8_DECLARE)};
#undef R8_DECLARE
static int r8_load(struct r8_api *a,void *lib){
 void *symbol;
#define R8_BIND(t,name,args) symbol=dlsym(lib,#name);if(!symbol||sizeof symbol!=sizeof a->name){puts("pair_symbol_missing=" #name);return -1;}memcpy(&a->name,&symbol,sizeof symbol);
 R8_API(R8_BIND)
#undef R8_BIND
 return 0;
}
static int r8_ext(struct r8_api *a,void *cert,const char *key,const char *value){
 void *ext=a->X509V3_EXT_conf_nid(NULL,NULL,a->OBJ_txt2nid(key),value);
 int ok;if(!ext)return -1;ok=a->X509_add_ext(cert,ext,-1);a->X509_EXTENSION_free(ext);return ok==1?0:-1;
}
static int r8_pem(struct r8_api *a,struct cp_plist *pair,const char *field,void *object,int key){
 void *bio=a->BIO_new(a->BIO_s_mem());unsigned char *data;int ok,n,rc=-1;
 if(!bio)return -1;
 data=malloc(8192);if(!data){a->BIO_free(bio);return -1;}
 ok=key?a->PEM_write_bio_PrivateKey(bio,object,NULL,NULL,0,NULL,NULL):a->PEM_write_bio_X509(bio,object);
 if(ok==1 && (n=a->BIO_read(bio,data,8192))>0 && n<8192 &&
    cp_plist_put(pair,0,field,CP_P_DATA,data,(size_t)n,0)>=0)rc=0;
 {volatile unsigned char *wipe=data;size_t i;for(i=0;i<8192;i++)wipe[i]=0;}
 free(data);a->BIO_free(bio);return rc;
}
static int r9_uuid(struct r8_api *a,char id[37]){
 const char *hex="0123456789ABCDEF";unsigned char rnd[16];unsigned i,j=0;
 if(a->RAND_bytes(rnd,16)!=1)return -1;
 rnd[6]=(rnd[6]&15)|64;rnd[8]=(rnd[8]&63)|128;
 for(i=0;i<16;i++){
  if(i==4||i==6||i==8||i==10)id[j++]='-';
  id[j++]=hex[rnd[i]>>4];id[j++]=hex[rnd[i]&15];
 }
 id[j]='\0';return 0;
}
static struct cp_plist *r8_generate(void *lib,const unsigned char *pem,size_t n,const char *buid){
 struct r8_api api,*a=&api;struct cp_plist *pair=NULL;
 void *bio=NULL,*bn=NULL,*rsa[3]={NULL,NULL,NULL},*key[3]={NULL,NULL,NULL},*cert=NULL;
 const char *names[3]={"RootCertificate","HostCertificate","DeviceCertificate"};
 unsigned i,j,len=0;int ok=0;unsigned char digest[64];char ski[41],host_id[37];
 if(!lib||!buid||strlen(buid)!=36||!pem||n<128||n>16384||memcmp(pem,"-----BEGIN RSA PUBLIC KEY-----",30)||r8_load(a,lib))return NULL;
 bio=a->BIO_new_mem_buf(pem,(int)n);if(!bio)goto done;
 rsa[2]=a->PEM_read_bio_RSAPublicKey(bio,NULL,NULL,NULL);
 if(!rsa[2]||a->RSA_bits(rsa[2])<2048||a->RSA_bits(rsa[2])>8192)goto done;
 pair=calloc(1,sizeof *pair);bn=a->BN_new();
 if(!pair||!bn||a->BN_set_word(bn,65537)!=1||cp_plist_add(pair,-1,CP_P_DICT,NULL,0,0)<0||
    cp_plist_put(pair,0,"DevicePublicKey",CP_P_DATA,pem,n,0)<0||r9_uuid(a,host_id)||
    cp_plist_put(pair,0,"HostID",CP_P_STRING,host_id,36,0)<0||
    cp_plist_put(pair,0,"SystemBUID",CP_P_STRING,buid,36,0)<0)goto done;
 for(i=0;i<3;i++){
  if(i<2){rsa[i]=a->RSA_new();if(!rsa[i]||a->RSA_generate_key_ex(rsa[i],2048,bn,NULL)!=1)goto done;}
  key[i]=a->EVP_PKEY_new();cert=a->X509_new();
  if(!key[i]||!cert||a->EVP_PKEY_set1_RSA(key[i],rsa[i])!=1||a->X509_set_version(cert,2)!=1||
     a->ASN1_INTEGER_set(a->X509_get_serialNumber(cert),i+1)!=1||
     a->ASN1_TIME_set_string(a->X509_getm_notBefore(cert),"250101000000Z")!=1||
     a->ASN1_TIME_set_string(a->X509_getm_notAfter(cert),"351231235959Z")!=1||
     a->X509_set_pubkey(cert,key[i])!=1||r8_ext(a,cert,"basicConstraints",i?"critical,CA:FALSE":"critical,CA:TRUE"))goto done;
  if(i==2){
   if(a->X509_pubkey_digest(cert,a->EVP_sha1(),digest,&len)!=1||len!=20)goto done;
   for(j=0;j<len;j++)sprintf(ski+j*2,"%02X",(unsigned)digest[j]);
   if(r8_ext(a,cert,"subjectKeyIdentifier",ski))goto done;
  }
  if(i&&r8_ext(a,cert,"keyUsage","critical,digitalSignature,keyEncipherment"))goto done;
  if(a->X509_sign(cert,key[0],a->EVP_sha256())<=0||a->X509_verify(cert,key[0])!=1||
     r8_pem(a,pair,names[i],cert,0))goto done;
  a->X509_free(cert);cert=NULL;
 }
 if(r8_pem(a,pair,"RootPrivateKey",key[0],1)||r8_pem(a,pair,"HostPrivateKey",key[1],1))goto done;
 ok=1;
done:
 if(bio)a->BIO_free(bio);
 if(bn)a->BN_free(bn);
 if(cert)a->X509_free(cert);
 for(i=0;i<3;i++){if(key[i])a->EVP_PKEY_free(key[i]);if(rsa[i])a->RSA_free(rsa[i]);}
 if(!ok&&pair){memset(pair,0,sizeof *pair);free(pair);pair=NULL;}
 return pair;
}
#ifndef R8_GENERATOR_ONLY
static struct cp_plist *r9_pair_new(struct cp_phone *phone,void *lib,char buid[37],int *retry){
 mmi_ld_stream stream;mmi_ld_channel channel;struct cp_plist *response,*pair=NULL;
 const unsigned char *key;size_t n;int id,rc;
 struct r8_api api;
 *retry=0;
 if (!buid[0] && (r8_load(&api,lib) || r9_uuid(&api,buid))) return NULL;
 response=malloc(sizeof *response);if(!response)return NULL;
 memset(&stream,0,sizeof stream);
 rc=cp_phone_connect(phone,62078,5000,&stream);
 if(rc){*retry=1;printf("pair_lockdown_connect=%d\n",rc);goto done;}
 if(mmi_ld_init(&channel,&stream,131072)){stream.close(stream.context);goto done;}
 puts("pair_lockdown_connected=1");
 rc=cp_ld_set_host_buid(&channel,(const unsigned char *)buid,36,response,5000);
 printf("pair_set_host_buid=%d\n",rc);
 if (!rc) {
  rc=cp_ld_get_value(&channel,"DevicePublicKey",response,8000);
  printf("pair_device_key_query=%d\n",rc);
 }
 mmi_ld_close(&channel);
 if(rc){*retry=(rc==MMI_LD_IO||rc==MMI_LD_TIMEOUT||rc==MMI_LD_EOF);goto done;}
 id=cp_plist_find(response,0,"Value");key=cp_plist_bytes(response,id,&n);
 if(key&&response->nodes[id].kind==CP_P_DATA){
  puts("pair_key_source=attached_iphone");
  pair=r8_generate(lib,key,n,buid);
  if(!pair)puts("pair_crypto_generation_failed=1");
 }
done:
 memset(response,0,sizeof *response);free(response);return pair;
}
#endif
#endif
