/* Synthetic runtime tests only. No phone, persistent identity or network I/O. */
#define _POSIX_C_SOURCE 200112L
#include <openssl/ssl.h>
#include <openssl/sha.h>
#include <openssl/ec.h>
#include <openssl/ecdsa.h>
#include <openssl/rand.h>
#include <openssl/x509.h>
#include <openssl/pem.h>
#include <sys/utsname.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static int move_bytes(BIO *from,BIO *to)
{
 unsigned char buf[4096];int n;
 while (BIO_ctrl_pending(from)>0) {
  n=BIO_read(from,buf,sizeof(buf));if(n<=0 || BIO_write(to,buf,n)!=n)return -1;
 }
 return 0;
}
static int tls_test(EVP_PKEY *key)
{
 SSL_CTX *cc=NULL,*sc=NULL;SSL *c=NULL,*s=NULL;X509 *cert=NULL;
 BIO *ci=NULL,*co=NULL,*si=NULL,*so=NULL;int rc=-1,i,ret,err;char buf[8];
 cert=X509_new();if(!cert)goto done;
 if(!X509_set_version(cert,2) || !ASN1_INTEGER_set(X509_get_serialNumber(cert),1) ||
    !X509_gmtime_adj(X509_getm_notBefore(cert),-60) || !X509_gmtime_adj(X509_getm_notAfter(cert),3600) ||
    !X509_set_pubkey(cert,key))goto done;
 if(!X509_NAME_add_entry_by_txt(X509_get_subject_name(cert),"CN",MBSTRING_ASC,(unsigned char*)"SYNTHETIC RAM TEST",-1,-1,0) ||
    !X509_set_issuer_name(cert,X509_get_subject_name(cert)) || !X509_sign(cert,key,EVP_sha256()))goto done;
 cc=SSL_CTX_new(TLS_client_method());sc=SSL_CTX_new(TLS_server_method());if(!cc||!sc)goto done;
 /* Verification disabled only for this generated in-memory synthetic peer. */
 SSL_CTX_set_verify(cc,SSL_VERIFY_NONE,NULL);
 if(!SSL_CTX_set_min_proto_version(cc,TLS1_2_VERSION) || !SSL_CTX_set_max_proto_version(cc,TLS1_2_VERSION) ||
    !SSL_CTX_set_min_proto_version(sc,TLS1_2_VERSION) || !SSL_CTX_set_max_proto_version(sc,TLS1_2_VERSION) ||
    SSL_CTX_use_certificate(sc,cert)!=1 || SSL_CTX_use_PrivateKey(sc,key)!=1 || SSL_CTX_check_private_key(sc)!=1)goto done;
 c=SSL_new(cc);s=SSL_new(sc);if(!c||!s)goto done;
 ci=BIO_new(BIO_s_mem());co=BIO_new(BIO_s_mem());si=BIO_new(BIO_s_mem());so=BIO_new(BIO_s_mem());
 if(!ci||!co||!si||!so)goto done;
 SSL_set_bio(c,ci,co);SSL_set_bio(s,si,so);SSL_set_connect_state(c);SSL_set_accept_state(s);
 for(i=0;i<100 && (!SSL_is_init_finished(c)||!SSL_is_init_finished(s));++i) {
  ret=SSL_do_handshake(c);if(ret!=1) { err=SSL_get_error(c,ret);if(err!=SSL_ERROR_WANT_READ&&err!=SSL_ERROR_WANT_WRITE)goto done; }
  if(move_bytes(co,si))goto done;
  ret=SSL_do_handshake(s);if(ret!=1) { err=SSL_get_error(s,ret);if(err!=SSL_ERROR_WANT_READ&&err!=SSL_ERROR_WANT_WRITE)goto done; }
  if(move_bytes(so,ci))goto done;
 }
 if(!SSL_is_init_finished(c)||!SSL_is_init_finished(s)||SSL_write(c,"mmi",3)!=3||move_bytes(co,si)||SSL_read(s,buf,sizeof(buf))!=3||memcmp(buf,"mmi",3))goto done;
 puts("tls12_memory_bio_handshake_and_data=passed synthetic_peer=1 phone_tested=0");rc=0;
done:
 if(c)SSL_free(c);else { if(ci)BIO_free(ci);if(co)BIO_free(co); }
 if(s)SSL_free(s);else { if(si)BIO_free(si);if(so)BIO_free(so); }
 if(cc)SSL_CTX_free(cc);if(sc)SSL_CTX_free(sc);if(cert)X509_free(cert);return rc;
}
int main(int argc,char **argv)
{
 static const unsigned char expected[32]={0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
 struct utsname u;FILE *f;char train[96];unsigned char digest[32],signature[128];unsigned n=sizeof(signature);
 EC_KEY *ec=NULL;EVP_PKEY *key=NULL;int rc=2;
 setvbuf(stdout,NULL,_IOLBF,0);alarm(30);puts("MMI_CRYPTO_SELFTEST_0.2");
 if(uname(&u)||strcmp(u.sysname,"QNX")||strcmp(u.machine,"HB_SH7785"))return 64;
 f=fopen("/dev/shmem/sw_trainname.txt","r");if(!f)return 65;
 if(!fgets(train,sizeof(train),f)){fclose(f);return 65;}fclose(f);train[strcspn(train,"\r\n")]=0;
 if(strcmp(train,"HN+_CN_AU3G_K0742"))return 66;
 if(!SHA256((const unsigned char*)"abc",3,digest)||memcmp(digest,expected,32))goto done;
 puts("sha256_known_answer=passed");
 if(argc!=1) {
  unsigned char seed[64];FILE *sf;int extra;
  if(argc!=3 || strcmp(argv[1],"--pc-seed") || strncmp(argv[2],"/fs/tmpfs/mmi-entropy-",22))return 67;
  sf=fopen(argv[2],"rb");if(!sf)return 68;
  if(fread(seed,1,sizeof(seed),sf)!=sizeof(seed)){fclose(sf);return 69;}
  extra=fgetc(sf);fclose(sf);
  if(extra!=EOF){OPENSSL_cleanse(seed,sizeof(seed));return 69;}
  if(unlink(argv[2])){OPENSSL_cleanse(seed,sizeof(seed));return 70;}
  RAND_seed(seed,sizeof(seed));OPENSSL_cleanse(seed,sizeof(seed));
  puts("entropy_source=pc_os_csprng_external_once native_entropy_verified=0 seed_file_removed=1");
 } else RAND_poll();
 if(RAND_status()!=1){puts("state=blocked_entropy_unavailable");rc=10;goto done;}
 puts("entropy_status=ready weak_seed_used=0");
 ec=EC_KEY_new_by_curve_name(NID_X9_62_prime256v1);if(!ec||EC_KEY_generate_key(ec)!=1)goto done;
 if(ECDSA_sign(0,digest,32,signature,&n,ec)!=1||ECDSA_verify(0,digest,32,signature,n,ec)!=1)goto done;
 digest[0]^=1;if(ECDSA_verify(0,digest,32,signature,n,ec)!=0)goto done;
 puts("p256_digest_sign_verify_and_tamper=passed key_persisted=0");
 key=EVP_PKEY_new();if(!key||EVP_PKEY_set1_EC_KEY(key,ec)!=1||tls_test(key))goto done;
 rc=0;
done:
 if(key)EVP_PKEY_free(key);if(ec)EC_KEY_free(ec);OPENSSL_cleanup();alarm(0);
 printf("crypto_selftest_exit=%d phone_authentication=not_tested\n",rc);puts("MMI_CRYPTO_SELFTEST_COMPLETE");return rc;
}
