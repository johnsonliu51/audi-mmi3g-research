/* SPDX-License-Identifier: GPL-3.0-only. Experimental native receiver candidate.
 * Implemented frontiers: inspection, software identity validation, bounded USBMUX v2.
 * Unsupported USB handoff, networking and native resource backends are reported.
 */
#define _POSIX_C_SOURCE 200112L
#include "../include/cp_auth.h"
#include "../include/cp_identity.h"
#include "../include/cp_usb.h"
#include "../include/cp_lockdown.h"
#include "../include/cp_selftest.h"
#include "../include/cp_carkit_control.h"
#include "../include/cp_lmgr_query.h"
#include "protocol/usbmux_host.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <sys/utsname.h>
#include <fcntl.h>
#include <sys/stat.h>

static volatile sig_atomic_t stopping;
static void stop(int signal_number)
{ (void)signal_number;if (stopping) _exit(124);stopping=1;alarm(3); }
static uint64_t now_ms(void)
{ struct timespec time;if (clock_gettime(CLOCK_MONOTONIC,&time)) return 0;return (uint64_t)time.tv_sec*1000+(unsigned)time.tv_nsec/1000000; }
struct transport_context { struct cp_usb *usb;unsigned writes; };
static int write_all(void *context,const uint8_t *data,size_t length,uint32_t timeout)
{ struct transport_context *c=context;if (stopping || !c->usb) return -1;++c->writes;return cp_usb_write(c->usb,data,length,timeout); }
static void close_transport(void *context)
{ struct transport_context *c=context;cp_usb_close(c->usb);c->usb=NULL; }
static void diagnostic(void *context,const char *event,uint32_t a,uint32_t b)
{ (void)context;printf("event=%s a=%lu b=%lu\n",event,(unsigned long)a,(unsigned long)b); }
static int platform(void)
{
    struct utsname system;FILE *file;char train[96];
    if (uname(&system) || strcmp(system.sysname,"QNX") || strcmp(system.machine,"HB_SH7785")) return -1;
    file=fopen("/dev/shmem/sw_trainname.txt","r");if (!file) return -1;
    if (!fgets(train,sizeof(train),file)) { fclose(file);return -1; }
    fclose(file);train[strcspn(train,"\r\n")]=0;
    return strcmp(train,"HN+_CN_AU3G_K0742")? -1:0;
}
static int version_exchange(struct cp_usb_info *info)
{
    struct transport_context context;char error[160]={0};mmi_mux_host *host;
    mmi_mux_host_transport transport;uint64_t start,now;unsigned char rx[8192];size_t length;int rc=10;
    memset(&context,0,sizeof(context));memset(&transport,0,sizeof(transport));
    context.usb=cp_usb_open(info,error,sizeof(error));
    printf("usb_acquisition=%s\n",error);if (!context.usb) return 10;
    host=calloc(1,sizeof(*host));if (!host) { close_transport(&context);return 2; }
    transport.context=&context;transport.write_all=write_all;transport.close_transport=close_transport;transport.diagnostic=diagnostic;
    if (mmi_mux_host_init(host,&transport)) goto done;
    start=now_ms();if (!start || mmi_mux_host_start(host,start,5000)) goto done;
    while (!stopping && host->state==MMI_MUX_HOST_WAIT_VERSION) {
        int read_result;
        now=now_ms();if (!now || now<start || now-start>=5000) break;
        length=0;read_result=cp_usb_read(context.usb,rx,sizeof(rx),&length,500);
        now=now_ms();if (!now || now<start) break;
        if (read_result<0) { mmi_mux_host_transport_failed(host,now);break; }
        if (length && mmi_mux_host_feed(host,rx,length,now)<0) break;
        if (mmi_mux_host_tick(host,now)<0) break;
    }
    if (!stopping && host->state==MMI_MUX_HOST_READY) {
        puts("usbmux_version_reply_validated=1 setup_sent=1");rc=0;
    } else puts("usbmux_version_reply_validated=0");
    now=now_ms();if (now) mmi_mux_host_close(host,now);
    mmi_mux_host_clear(host);
done:
    close_transport(&context);free(host);
    printf("usb_write_calls=%u\n",context.writes);return rc;
}
static int add_value(struct cp_plist *out,const char *name,const struct cp_plist *response)
{
    int id=cp_plist_find(response,0,"Value");const struct cp_plist_node *n;
    if (id<0) return -1;n=&response->nodes[id];
    if ((n->kind!=CP_P_STRING && n->kind!=CP_P_DATA) || !n->length || n->length>16384 || cp_plist_key(out,0,name)<0) return -1;
    return cp_plist_add(out,0,n->kind,response->bytes+n->offset,n->length,0)<0?-1:0;
}
static int export_values(const struct cp_plist *p,const char *path)
{
    unsigned char *buffer;size_t length,offset=0;int fd,result=-1;ssize_t n;
    if (!path) return 0;
    {
        const char *prefix="/fs/tmpfs/mmi-carplay-values-",*suffix;
        if (strncmp(path,prefix,strlen(prefix)) || strlen(path)>160) return -1;
        suffix=path+strlen(prefix);
        if (!*suffix || strspn(suffix,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.")!=strlen(suffix)) return -1;
    }
    buffer=malloc(131072);if (!buffer) return -1;
    if (cp_plist_xml(p,buffer,131072,&length)) { free(buffer);return -1; }
    fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0600);if (fd<0) { free(buffer);return -1; }
    while (offset<length) { n=write(fd,buffer+offset,length-offset);if (n<=0) goto done;offset+=(size_t)n; }
    result=0;
done:
    if (close(fd)) result=-1;memset(buffer,0,131072);free(buffer);return result;
}
static struct cp_plist *read_pair(const char *path)
{
    struct stat status;FILE *f;unsigned char *data;size_t n;struct cp_plist *p;
    if (!path || lstat(path,&status) || !S_ISREG(status.st_mode) || status.st_uid!=geteuid() || (status.st_mode&077) || status.st_size<1 || status.st_size>65536) return NULL;
    f=fopen(path,"rb");if (!f) return NULL;data=malloc(65537);p=malloc(sizeof(*p));
    if (!data || !p) { free(data);free(p);fclose(f);return NULL; }
    n=fread(data,1,65537,f);if (ferror(f) || n>65536 || cp_plist_parse(p,data,n)) { free(p);p=NULL; }
    fclose(f);memset(data,0,65537);free(data);return p;
}
static int cancelled(void *context) { (void)context;return stopping!=0; }
static int lockdown_exchange(struct cp_usb_info *info,const char *mode,const char *pair_path,const char *values_path,struct cp_soft_identity *identity,const char *ssl_library,const char *crypto_library)
{
    static const char *keys[]={"DevicePublicKey","WiFiAddress","ProductVersion"};
    struct cp_phone *phone;struct cp_plist *response=NULL,*values=NULL,*pair=NULL;mmi_ld_stream stream;mmi_ld_channel channel;
    char error[160]={0};unsigned i;int rc=10,id;
    memset(&channel,0,sizeof(channel));channel.closed=1;
    phone=cp_phone_open(info,error,sizeof(error));printf("phone_transport=%s\n",phone?"usbmux_ready":error);if (!phone) return 10;
    if (!strcmp(mode,"--phone-carkit") || !strcmp(mode,"--phone-control") || !strcmp(mode,"--run")) {
        struct cp_wired_config config;enum cp_wired_state state;
        pair=read_pair(pair_path);if (!pair) { puts("state=blocked_pair_record_missing_or_invalid");goto done; }
        if (cp_carkit_open(phone,pair,ssl_library,crypto_library,&stream,error,sizeof(error))) { puts("state=blocked_carkit_or_tls");goto done; }
        if (!strcmp(mode,"--phone-carkit")) { puts("carkit_service_open=1 iap2_authentication=not_started");stream.close(stream.context);rc=0;goto done; }
        memset(&config,0,sizeof(config));config.name="MMI3G Development";config.model="Native Receiver";config.manufacturer="Local Development";config.serial="K0742-DEVELOPMENT";config.firmware="0.4";config.hardware="SH7785";config.usb_interface=info->interface_number;config.identity=cp_identity_provider(identity);
        rc=cp_carkit_control(&stream,&config,20000,cancelled,NULL,&state);stream.close(stream.context);
        printf("wired_control_state=%u iap2_authentication_accepted=%u\n",(unsigned)state,rc?0u:1u);
        if (rc) { puts("state=blocked_iap2_identification_or_authentication");rc=10; }
        else if (!strcmp(mode,"--run")) { puts("state=blocked_usb_network_airplay_listener_native_resource_backends");rc=10; }
        goto done;
    }
    if (cp_phone_connect(phone,62078,5000,&stream)) { puts("state=blocked_lockdown_tcp");goto done; }
    if (mmi_ld_init(&channel,&stream,131072)) { stream.close(stream.context);goto done; }
    response=malloc(sizeof(*response));values=malloc(sizeof(*values));if (!response || !values) goto done;
    if (!strcmp(mode,"--phone-pair")) {
        pair=read_pair(pair_path);if (!pair) { puts("state=blocked_pair_record_missing_or_invalid");goto done; }
        id=cp_ld_pair(&channel,pair,response,15000);
        if (id==CP_LD_PENDING) puts("pair_result=phone_trust_dialog_pending");
        else if (id==CP_LD_DENIED) puts("pair_result=user_denied_no_retry");
        else if (id==CP_LD_LOCKED) puts("pair_result=phone_locked");
        else if (id) puts("pair_result=failed");
        else { puts("pair_result=phone_accepted mfi_authentication=not_tested");rc=0; }goto done;
    }
    cp_plist_init(values);if (cp_plist_add(values,-1,CP_P_DICT,NULL,0,0)<0) goto done;
    for (i=0;i<3 && !stopping;++i) {
        id=cp_ld_get_value(&channel,keys[i],response,5000);printf("lockdown_value=%s result=%d\n",keys[i],id);
        if (id || add_value(values,keys[i],response)) goto done;
    }
    if (stopping) goto done;
    if (export_values(values,values_path)) { puts("public_phone_values_export=failed");goto done; }
    printf("public_phone_values_received=3 exported_to_unique_ram=%u pairing_attempted=0\n",values_path?1u:0u);rc=0;
done:
    mmi_ld_close(&channel);
    if (response) { memset(response,0,sizeof(*response));free(response); }
    if (values) { memset(values,0,sizeof(*values));free(values); }
    if (pair) { memset(pair,0,sizeof(*pair));free(pair); }
    if (cp_phone_close(phone)) { puts("phone_cleanup=stream_still_owned");rc=2; }return rc;
}
int main(int argc,char **argv)
{
    const char *mode=argc>1?argv[1]:"--inspect";
    const char *directory="/HBpersistence/mmi-carplay/identity",*library=NULL,*pair_path=NULL,*values_path=NULL,*ssl_library=NULL;
    struct cp_soft_identity *identity=NULL;struct cp_usb_info info;char error[160]={0};int rc=10,i;
    setvbuf(stdout,NULL,_IONBF,0);
    if (!strcmp(mode,"--help")) {
        puts("mmi-carplay-receiver --inspect | --self-test | --display-query | --identity-check | --phone-version | --phone-lockdown | --phone-pair | --phone-carkit | --phone-control | --run");
        puts("Options: --identity-dir DIR --crypto-library FILE --tls-library FILE --pair-record FILE --values-out UNIQUE_RAM_PATH");
        puts("Development candidate. No usable CarPlay session/media backend yet. No identity is bundled.");return 0;
    }
    if (strcmp(mode,"--inspect") && strcmp(mode,"--self-test") && strcmp(mode,"--display-query") && strcmp(mode,"--identity-check") && strcmp(mode,"--phone-version") && strcmp(mode,"--phone-lockdown") && strcmp(mode,"--phone-pair") && strcmp(mode,"--phone-carkit") && strcmp(mode,"--phone-control") && strcmp(mode,"--run")) return 64;
    for (i=2;i<argc;++i) {
        if (!strcmp(argv[i],"--identity-dir") && i+1<argc) directory=argv[++i];
        else if (!strcmp(argv[i],"--crypto-library") && i+1<argc) library=argv[++i];
        else if (!strcmp(argv[i],"--tls-library") && i+1<argc) ssl_library=argv[++i];
        else if (!strcmp(argv[i],"--pair-record") && i+1<argc) pair_path=argv[++i];
        else if (!strcmp(argv[i],"--values-out") && i+1<argc) values_path=argv[++i];
        else return 64;
    }
    puts("MMI_CARPLAY_RECEIVER_0.5");
    if (platform()) { puts("state=wrong_platform");return 65; }
    signal(SIGINT,stop);signal(SIGTERM,stop);signal(SIGALRM,stop);alarm(45);
    if (!strcmp(mode,"--self-test")) { rc=cp_selftest()?2:0;goto done; }
    if (!strcmp(mode,"--display-query")) { rc=cp_lmgr_query();goto done; }
    if (!strcmp(mode,"--identity-check") || !strcmp(mode,"--phone-control") || !strcmp(mode,"--run")) {
        identity=cp_identity_open(directory,library,error,sizeof(error));printf("identity_status=%s\n",error);
        if (!identity) { puts("state=blocked_missing_identity_or_crypto");goto done; }
        puts("local_identity_key_match=1 phone_identity_acceptance=not_tested");
        if (!strcmp(mode,"--identity-check")) { rc=0;goto done; }
    }
    rc=cp_usb_inspect(&info,error,sizeof(error));
    printf("usb_status=%s\n",error);
    printf("phones=%u bus=%u address=%u stack_reported_configuration=%u usbmux_eligible=%u\n",
           info.phones,info.bus,info.address,info.configuration,info.eligible);
    if (rc) goto done;
    if (!strcmp(mode,"--inspect")) { rc=0;goto done; }
    if (!info.eligible) { puts("state=blocked_original_usb_client_handoff_required");rc=10;goto done; }
    if (!strcmp(mode,"--phone-lockdown") || !strcmp(mode,"--phone-pair") || !strcmp(mode,"--phone-carkit") || !strcmp(mode,"--phone-control") || !strcmp(mode,"--run")) {
        rc=lockdown_exchange(&info,mode,pair_path,values_path,identity,ssl_library,library);goto done;
    }
    rc=version_exchange(&info);
done:
    cp_identity_close(identity);alarm(0);
    puts("carplay_session=0 video_output=0 audio_output=0 input_ownership_changed=0 persistent_writes=0");
    printf("receiver_exit=%d\n",stopping?124:rc);puts("MMI_CARPLAY_RECEIVER_COMPLETE");
    return stopping?124:rc;
}
