/* SPDX-License-Identifier: GPL-3.0-only. Native USB API from migrated SDK.
 * Intended for one bounded receiver experiment per process, not autostart.
 */
#define _POSIX_C_SOURCE 200112L
#define _QNX_SOURCE 1
#include "../include/cp_usb.h"
#include <sys/usbdi.h>
#include <dlfcn.h>
#include <pthread.h>
#include <time.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "qnx_bulk_wait.h"

#define BUFFER_SIZE 8192u
struct api {
    int (*connect)(usbd_connect_parm_t *,struct usbd_connection **);
    int (*disconnect)(struct usbd_connection *);
    int (*info)(struct usbd_connection *,_uint32,usbd_hcd_info_t *);
    int (*topology)(struct usbd_connection *,_uint8,usbd_bus_topology_t *);
    int (*attach)(struct usbd_connection *,usbd_device_instance_t *,size_t,struct usbd_device **);
    int (*detach)(struct usbd_device *);
    usbd_device_descriptor_t *(*device)(struct usbd_device *,struct usbd_desc_node **);
    usbd_descriptors_t *(*parse)(struct usbd_device *,struct usbd_desc_node *,_uint8,int,struct usbd_desc_node **);
    int (*open_pipe)(struct usbd_device *,usbd_descriptors_t *,struct usbd_pipe **);
    int (*close_pipe)(struct usbd_pipe *);
    int (*abort_pipe)(struct usbd_pipe *);
    struct usbd_urb *(*alloc_urb)(struct usbd_urb *);
    struct usbd_urb *(*free_urb)(struct usbd_urb *);
    void *(*alloc)(size_t);
    void (*free)(void *);
    int (*bulk)(struct usbd_urb *,_uint32,void *,_uint32);
    int (*control)(struct usbd_urb *,_uint32,_uint16,_uint16,_uint16,_uint16,void *,_uint32);
    int (*io)(struct usbd_urb *,struct usbd_pipe *,void (*)(struct usbd_urb *,struct usbd_pipe *,void *),void *,_uint32);
    int (*status)(struct usbd_urb *,_uint32 *,_uint32 *);
};
struct cp_usb {
    struct api a;void *library;struct usbd_connection *connection;struct usbd_device *device;
    struct usbd_pipe *in,*out,*control;struct usbd_urb *urb;void *buffer;
    unsigned out_packet;
    struct bulk_wait bulk_wait; /* synchronous TX only */
    struct bulk_wait rx_wait;
    struct usbd_urb *rx_urb;
    unsigned char *rx_data;
    uint64_t rx_started;
    unsigned rx_request,rx_packet,rx_completed,rx_slow;

    usbd_device_ident_t filter;
    usbd_funcs_t funcs;
};
static pthread_mutex_t notice_lock=PTHREAD_MUTEX_INITIALIZER;
static struct { struct cp_usb_info target;usbd_device_instance_t instance;int ready,removed; } notice;
static void error_text(char *out,size_t capacity,const char *text)
{ if (out && capacity) { size_t n=strlen(text);if (n>=capacity) n=capacity-1;memcpy(out,text,n);out[n]=0; } }
static struct cp_usb *load_backend(char *error,size_t capacity)
{
    struct cp_usb *u=calloc(1,sizeof(*u));
    if (!u) { error_text(error,capacity,"USB backend allocation failed");return NULL; }
    u->library=dlopen("/lib/libusbdi.so.2",RTLD_NOW|RTLD_LOCAL);
    if (!u->library) { error_text(error,capacity,"libusbdi unavailable");free(u);return NULL; }
#define LOAD(member,type,name) u->a.member=(type)dlsym(u->library,name);if (!u->a.member) goto missing
    LOAD(connect,int (*)(usbd_connect_parm_t *,struct usbd_connection **),"usbd_connect");
    LOAD(disconnect,int (*)(struct usbd_connection *),"usbd_disconnect");
    LOAD(info,int (*)(struct usbd_connection *,_uint32,usbd_hcd_info_t *),"usbd_hcd_ext_info");
    LOAD(topology,int (*)(struct usbd_connection *,_uint8,usbd_bus_topology_t *),"usbd_topology_ext");
    LOAD(attach,int (*)(struct usbd_connection *,usbd_device_instance_t *,size_t,struct usbd_device **),"usbd_attach");
    LOAD(detach,int (*)(struct usbd_device *),"usbd_detach");
    LOAD(device,usbd_device_descriptor_t *(*)(struct usbd_device *,struct usbd_desc_node **),"usbd_device_descriptor");
    LOAD(parse,usbd_descriptors_t *(*)(struct usbd_device *,struct usbd_desc_node *,_uint8,int,struct usbd_desc_node **),"usbd_parse_descriptors");
    LOAD(open_pipe,int (*)(struct usbd_device *,usbd_descriptors_t *,struct usbd_pipe **),"usbd_open_pipe");
    LOAD(close_pipe,int (*)(struct usbd_pipe *),"usbd_close_pipe");
    LOAD(abort_pipe,int (*)(struct usbd_pipe *),"usbd_abort_pipe");
    LOAD(alloc_urb,struct usbd_urb *(*)(struct usbd_urb *),"usbd_alloc_urb");
    LOAD(free_urb,struct usbd_urb *(*)(struct usbd_urb *),"usbd_free_urb");
    LOAD(alloc,void *(*)(size_t),"usbd_alloc");LOAD(free,void (*)(void *),"usbd_free");
    LOAD(bulk,int (*)(struct usbd_urb *,_uint32,void *,_uint32),"usbd_setup_bulk");
    LOAD(control,int (*)(struct usbd_urb *,_uint32,_uint16,_uint16,_uint16,_uint16,void *,_uint32),"usbd_setup_vendor");
    LOAD(io,int (*)(struct usbd_urb *,struct usbd_pipe *,void (*)(struct usbd_urb *,struct usbd_pipe *,void *),void *,_uint32),"usbd_io");
    LOAD(status,int (*)(struct usbd_urb *,_uint32 *,_uint32 *),"usbd_urb_status");
#undef LOAD
    return u;
missing:
    error_text(error,capacity,"required USB API unavailable");dlclose(u->library);free(u);return NULL;
}
/* All USB callbacks refer to the owning transport. Only recycle a DMA
 * allocation after abort has delivered the outstanding completion. */
static int mux_retired;
int cp_usb_reopen_safe(void){return !mux_retired;}
static int drain_transfer(struct bulk_wait *w,const char *direction){
    unsigned i;
    struct timespec pause={0,5000000L};
    if(!w->pending)return 0;
    for(i=0;i<161;i++){
        if(!sem_trywait(&w->done)){
            w->pending=0;
            printf("mux_drain=%s result=completed\n",direction);
            return 0;
        }
        if(errno!=EINTR && errno!=EAGAIN)break;
        nanosleep(&pause,NULL);
    }
    printf("mux_drain=%s result=quarantined\n",direction);
    return -1;
}
/* libusbdi may decrement its reference after signaling our completion. */
static int release_endpoint(struct cp_usb *u,struct usbd_pipe *pipe,const char *name)
{
    const struct timespec pause = {0, 5000000L};
    unsigned attempt;
    int rc, status;
    for (attempt=1; ; ++attempt) {
        errno=0;
        rc = pipe ? u->a.close_pipe(pipe) : u->a.detach(u->device);
        status = rc == -1 && errno ? errno : rc;
        if (!rc || status != EBUSY || attempt == 41) break;
        nanosleep(&pause,NULL);
    }
    printf("mux_release=%s attempts=%u status=%d\n",name,attempt,status);
    return status;
}
void cp_usb_close(struct cp_usb *u)
{
    int result=0;
    if (!u) return;
    if (u->in) result|=u->a.abort_pipe(u->in);
    if (u->out) result|=u->a.abort_pipe(u->out);
    if (u->control) result|=u->a.abort_pipe(u->control);
    result|=drain_transfer(&u->rx_wait,"in");
    result|=drain_transfer(&u->bulk_wait,"out");
    if (u->rx_wait.pending || u->bulk_wait.pending) {
        mux_retired=1;puts("usb_cleanup=retained_pending_until_process_exit");return;
    }
    if (u->in) result|=release_endpoint(u,u->in,"in");
    if (u->out) result|=release_endpoint(u,u->out,"out");
    if (u->control) result|=release_endpoint(u,u->control,"control");
    if (!result && u->device) result=release_endpoint(u,NULL,"device");
    if (result) {
        mux_retired=1;puts("usb_cleanup=deferred_to_process_exit");return;
    }
    if (u->rx_urb) u->a.free_urb(u->rx_urb);
    if (u->rx_data) u->a.free(u->rx_data);
    if (u->urb) u->a.free_urb(u->urb);
    if (u->buffer) u->a.free(u->buffer);
    if (u->connection && u->a.disconnect(u->connection)) {
        mux_retired=1;puts("usb_cleanup=disconnect_failed");return;
    }
    bulk_wait_release(&u->rx_wait);bulk_wait_release(&u->bulk_wait);
    printf("mux_cleanup=drained rx_completions=%u\n",u->rx_completed);
    dlclose(u->library);free(u);
}
static int match_interface(struct cp_usb *u,struct usbd_device *device,struct cp_usb_info *info,int open_pipes)
{
    struct usbd_desc_node *configuration_node=NULL,*root=NULL;
    usbd_device_descriptor_t *dd;
    unsigned index,matches=0;
    if (!info->configuration || info->configuration>255) return -1;
    dd=u->a.device(device,&root);
    if(!dd || !root || dd->idVendor!=0x05ac || dd->idProduct!=0x12a8)return -1;
    for(index=0;index<8;++index){
        struct usbd_desc_node *node=NULL;
        usbd_descriptors_t *cfg=u->a.parse(device,root,2,(int)index,&node);
        if(!cfg || !node)break;
        if(cfg->configuration.bConfigurationValue==info->configuration){configuration_node=node;break;}
    }
    if(!configuration_node)return -1;
    for (index=0;index<32;++index) {
        struct usbd_desc_node *node=NULL;
        usbd_descriptors_t *interface=u->a.parse(device,configuration_node,4,index,&node);
        unsigned ep,ins=0,outs=0;usbd_descriptors_t *in=NULL,*out=NULL,*control=NULL;
        if (!interface) break;
        if (!node || interface->interface.bLength<9 || interface->interface.bDescriptorType!=4) return -1;
        if (interface->interface.bInterfaceClass!=0xff || interface->interface.bInterfaceSubClass!=0xfe ||
            interface->interface.bInterfaceProtocol!=2 || interface->interface.bAlternateSetting!=0) continue;
        for (ep=0;ep<16;++ep) {
            usbd_descriptors_t *descriptor=u->a.parse(device,node,5,ep,NULL);
            unsigned address,kind;
            if (!descriptor) break;
            if (descriptor->endpoint.bLength<7 || descriptor->endpoint.bDescriptorType!=5) return -1;
            address=descriptor->endpoint.bEndpointAddress;kind=descriptor->endpoint.bmAttributes&3;
            if (!address && !kind) control=descriptor;
            if (kind!=2 || !(address&15)) continue;
            if (address&128) { ++ins;in=descriptor; } else { ++outs;out=descriptor; }
        }
        if (ep==16 || ins!=1 || outs!=1 || !in || !out) return -1;
        if (++matches>1) return -1;
        if (!open_pipes) {
            info->interface_number=interface->interface.bInterfaceNumber;info->alternate=0;
            info->in_address=in->endpoint.bEndpointAddress;info->out_address=out->endpoint.bEndpointAddress;
            info->in_packet=in->endpoint.wMaxPacketSize&0x7ff;info->out_packet=out->endpoint.wMaxPacketSize&0x7ff;
            if (!info->in_packet || !info->out_packet || info->in_packet>512 || info->out_packet>512) return -1;
        } else {
            if(!control)control=u->a.parse(device,NULL,1,0,NULL);
            if (info->interface_number!=interface->interface.bInterfaceNumber ||
                info->in_address!=in->endpoint.bEndpointAddress || info->out_address!=out->endpoint.bEndpointAddress ||
                info->in_packet!=((unsigned)in->endpoint.wMaxPacketSize&0x7ffu) || info->out_packet!=((unsigned)out->endpoint.wMaxPacketSize&0x7ffu) || !control) return -1;
            if (u->a.open_pipe(device,control,&u->control) || u->a.open_pipe(device,in,&u->in) || u->a.open_pipe(device,out,&u->out)) return -1;
        }
    }
    if (index==32) return -1;
    info->eligible=matches==1;return 0;
}
int cp_usb_inspect(struct cp_usb_info *info,char *error,size_t capacity)
{
    struct cp_usb *u;usbd_connect_parm_t parameters;unsigned bus;int result=0;
    if (!info) return -1;memset(info,0,sizeof(*info));
    u=load_backend(error,capacity);if (!u) return -1;
    memset(&parameters,0,sizeof(parameters));parameters.path="/dev/io-usb/io-usb";
    parameters.vusb=USB_VERSION;parameters.vusbd=USBD_VERSION;parameters.connect_wait=1;
    if (u->a.connect(&parameters,&u->connection)) { error_text(error,capacity,"USB server connection failed");cp_usb_close(u);return -1; }
    for (bus=0;bus<8;++bus) {
        usbd_hcd_info_t hcd;usbd_bus_topology_t tree;unsigned address;
        memset(&hcd,0,sizeof(hcd));if (u->a.info(u->connection,bus,&hcd)) continue;
        memset(&tree,0xff,sizeof(tree));if (u->a.topology(u->connection,(_uint8)bus,&tree)) { result=-1;break; }
        for (address=1;address<64;++address) {
            usbd_device_instance_t instance;struct usbd_device *device=NULL;usbd_device_descriptor_t *descriptor;
            if (tree.ports[address].upstream_devno==0xff) continue;
            memset(&instance,0xff,sizeof(instance));instance.path=(_uint8)bus;instance.devno=(_uint8)address;
            if (u->a.attach(u->connection,&instance,0,&device) || !device) continue;
            descriptor=u->a.device(device,NULL);
            if (descriptor && descriptor->bLength>=18 && descriptor->idVendor==0x05ac && descriptor->idProduct==0x12a8) {
                ++info->phones;info->bus=bus;info->address=address;info->generation=instance.generation;info->configuration=instance.config;
                if (match_interface(u,device,info,0)) result=-1;
            }
            if (u->a.detach(device)) result=-1;
        }
    }
    cp_usb_close(u);
    if (result) { error_text(error,capacity,"descriptor query failed");return -1; }
    if (info->phones!=1) { error_text(error,capacity,info->phones?"multiple phones; no selection":"test iPhone not present");return 10; }
    error_text(error,capacity,info->eligible?"selected configuration has USBMUX candidate":"selected configuration has no USBMUX; original-client handoff required");
    return 0;
}
static int same_device(usbd_device_instance_t *instance)
{ return instance->path==notice.target.bus && instance->devno==notice.target.address && instance->generation==notice.target.generation; }
static void inserted(struct usbd_connection *connection,usbd_device_instance_t *instance)
{
    (void)connection;pthread_mutex_lock(&notice_lock);
    if (same_device(instance) && instance->config==notice.target.configuration && instance->iface==notice.target.interface_number && instance->alternate==notice.target.alternate) {
        notice.instance=*instance;notice.ready=1;
    }
    pthread_mutex_unlock(&notice_lock);
}
static void removed(struct usbd_connection *connection,usbd_device_instance_t *instance)
{ (void)connection;pthread_mutex_lock(&notice_lock);if (same_device(instance)) notice.removed=1;pthread_mutex_unlock(&notice_lock); }
static int was_removed(void)
{ int result;pthread_mutex_lock(&notice_lock);result=notice.removed;pthread_mutex_unlock(&notice_lock);return result; }
static int completion(struct cp_usb *u,uint32_t requested,size_t *actual,int result)
{
    _uint32 status=0,length=0;
    if (u->a.status(u->urb,&status,&length) || length>requested) return -1;
    *actual=length;
    if (was_removed()) return -1;
    if ((status&USBD_URB_STATUS_MASK)==USBD_STATUS_TIMEOUT || result==ETIMEDOUT) return 1;
    if (result || (status&USBD_URB_STATUS_MASK)!=USBD_STATUS_CMP || (status&USBD_USB_STATUS_MASK)) return -1;
    return 0;
}
struct cp_usb *cp_usb_open(const struct cp_usb_info *input,char *error,size_t capacity)
{
    struct cp_usb *u=NULL;struct cp_usb_info info;
    usbd_connect_parm_t parameters;
    usbd_device_instance_t instance;unsigned attempt;int ready=0,rc;size_t actual=0;
    struct timespec pause_time;
    if (mux_retired || !input || input->phones!=1 || !input->eligible) { error_text(error,capacity,"selected configuration is not an eligible USBMUX interface");return NULL; }
    info=*input;u=load_backend(error,capacity);if (!u) return NULL;
    pthread_mutex_lock(&notice_lock);memset(&notice,0,sizeof(notice));notice.target=info;pthread_mutex_unlock(&notice_lock);
    memset(&u->filter,0xff,sizeof(u->filter));u->filter.vendor=0x05ac;u->filter.device=0x12a8;u->filter.dclass=0xff;u->filter.subclass=0xfe;u->filter.protocol=2;
    memset(&u->funcs,0,sizeof(u->funcs));u->funcs.nentries=_USBDI_NFUNCS;u->funcs.insertion=inserted;u->funcs.removal=removed;
    memset(&parameters,0,sizeof(parameters));parameters.path="/dev/io-usb/io-usb";parameters.vusb=USB_VERSION;
    parameters.vusbd=USBD_VERSION;parameters.ident=&u->filter;parameters.funcs=&u->funcs;parameters.connect_wait=1;
    if (u->a.connect(&parameters,&u->connection)) { error_text(error,capacity,"exclusive client registration failed");goto failed; }
    pause_time.tv_sec=0;pause_time.tv_nsec=10000000;
    for (attempt=0;attempt<100;++attempt) {
        pthread_mutex_lock(&notice_lock);ready=notice.ready && !notice.removed;instance=notice.instance;pthread_mutex_unlock(&notice_lock);
        if (ready || was_removed()) break;nanosleep(&pause_time,NULL);
    }
    if (!ready) { error_text(error,capacity,"matching interface callback unavailable; no acquisition attempted");goto failed; }
    rc=u->a.attach(u->connection,&instance,0,&u->device);
    if (rc || !u->device) { error_text(error,capacity,rc==EBUSY?"interface busy; original clients unchanged":"exclusive attachment failed");goto failed; }
    if (instance.config!=info.configuration || instance.iface!=info.interface_number || instance.alternate!=info.alternate || match_interface(u,u->device,&info,1)) {
        error_text(error,capacity,"interface changed during acquisition");goto failed;
    }
    u->urb=u->a.alloc_urb(NULL);u->buffer=u->a.alloc(BUFFER_SIZE);u->out_packet=info.out_packet;
    u->rx_urb=u->a.alloc_urb(NULL);u->rx_data=u->a.alloc(512);u->rx_packet=info.in_packet;
    if (!u->urb || !u->buffer || !u->rx_urb || !u->rx_data || !u->rx_packet || u->rx_packet>512) { error_text(error,capacity,"USB allocation failed");goto failed; }
    /* Standard device GET_CONFIGURATION; no selection or vendor state change. */
    memset(u->buffer,0,BUFFER_SIZE);
    if (u->a.control(u->urb,URB_DIR_IN,8,0,0,0,u->buffer,1)) { error_text(error,capacity,"GET_CONFIGURATION setup failed");goto failed; }
    rc=u->a.io(u->urb,u->control,NULL,NULL,1000);
    if (completion(u,1,&actual,rc) || actual!=1 || ((unsigned char *)u->buffer)[0]!=info.configuration) {
        error_text(error,capacity,"active configuration not independently confirmed");goto failed;
    }
    error_text(error,capacity,"exclusive USBMUX pipes acquired; GET_CONFIGURATION confirmed");return u;
failed:
    fprintf(stderr,"usbmux_acquire_failed detail=%s\n",error && capacity ? error : "unavailable");
    cp_usb_close(u);return NULL;
}
static uint64_t monotonic_ms(void)
{
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC,&time)) return 0;
    return (uint64_t)time.tv_sec*1000+(unsigned)time.tv_nsec/1000000;
}
static uint32_t time_left(uint64_t start,uint32_t timeout)
{
    uint64_t now=monotonic_ms();
    if (!now || now<start || now-start>=timeout) return 0;
    return timeout-(uint32_t)(now-start);
}
int cp_usb_write(struct cp_usb *u,const unsigned char *data,size_t length,uint32_t timeout)
{
    size_t offset=0,chunk;
    _uint32 actual=0;
    int rc;
    uint64_t start;
    uint32_t remaining;
    if (!u || !data || !length || !timeout || timeout>2000 || !u->out_packet) {
        fprintf(stderr,"usb_bulk path=mux_out phase=arguments timeout=%lu\n",(unsigned long)timeout);
        return -1;
    }
    if (was_removed() || u->bulk_wait.pending) {
        fprintf(stderr,"usb_bulk path=mux_out phase=unavailable pending=%d\n",u->bulk_wait.pending);
        return -1;
    }
    start=monotonic_ms();
    for (;;) {
        chunk=length-offset;
        if (chunk>BUFFER_SIZE) chunk=BUFFER_SIZE;
        if (chunk) memcpy(u->buffer,data+offset,chunk);
        remaining=time_left(start,timeout);
        if (!start || !remaining) { fputs("usb_bulk path=mux_out phase=deadline\n",stderr);return -1; }
        rc=u->a.bulk(u->urb,URB_DIR_OUT,u->buffer,(_uint32)chunk);
        if (rc) { fprintf(stderr,"usb_bulk path=mux_out phase=setup rc=%d\n",rc);return -1; }
        rc=bulk_transfer(&u->bulk_wait,u->a.io,u->a.status,u->urb,u->out,remaining,
                         (_uint32)chunk,0,"mux_out",&actual);
        if (rc || was_removed()) return -1;
        offset+=chunk;
        if (!chunk || (offset==length && length%u->out_packet)) return 0;
    }
}
/* Never let a 5ms CarKit poll cancel the phone's USB transaction.
 * One outstanding read of one endpoint packet. USBMUX framing reassembles
 * packets independently of transfer boundaries. TX has separate DMA/URB. */
int cp_usb_read(struct cp_usb *u,unsigned char *data,size_t capacity,size_t *length,uint32_t timeout)
{
    struct bulk_wait *w;
    struct timespec delay={0,1000000L};
    uint64_t start,t;_uint32 actual=0,status=0;int rc,result;
    if(!u||!data||!capacity||!length||!timeout||timeout>2000)return -1;
    *length=0;
    if(was_removed()||!u->rx_packet||!u->rx_data||!u->rx_urb)return -1;
    start=monotonic_ms();if(!start)return -1;
    w=&u->rx_wait;
    if(!w->initialized){
        if(sem_init(&w->done,0,0))return -1;
        w->initialized=1;
    }
    if(!w->pending){
        u->rx_request=capacity<u->rx_packet?(unsigned)capacity:u->rx_packet;
        rc=u->a.bulk(u->rx_urb,URB_DIR_IN|URB_SHORT_XFER_OK,u->rx_data,u->rx_request);
        if(rc){printf("mux_rx_setup_error=%d\n",rc);return -1;}
        u->rx_started=start;u->rx_slow=0;w->pending=1;
        rc=u->a.io(u->rx_urb,u->in,bulk_notification,w,2000);
        if(rc){w->pending=0;printf("mux_rx_submit_error=%d\n",rc);return -1;}
    }
    for(;;){
        if(!sem_trywait(&w->done))break;
        if(errno!=EAGAIN && errno!=EINTR){printf("mux_rx_wait_error=%d\n",errno);return -1;}
        if(was_removed())return -1;
        t=monotonic_ms();
        if(!t||t<start||t<u->rx_started)return -1;
        if(t-u->rx_started>=3500){puts("mux_rx_stalled=1 action=abort_and_drain");return -1;}
        if(t-u->rx_started>=1250&&!u->rx_slow){u->rx_slow=1;puts("mux_rx_late=1 retained=1");}
        if(t-start>=timeout)return 1;
        nanosleep(&delay,NULL);
    }
    w->pending=0;
    rc=u->a.status(u->rx_urb,&status,&actual);
    result=bulk_completion_result(rc,status,actual,u->rx_request,1);
    ++u->rx_completed;
    if(u->rx_completed<=12 || result<0 || u->rx_slow)
        printf("mux_rx=%u request=%u actual=%lu status=0x%08lx rc=%d result=%d\n",u->rx_completed,u->rx_request,
          (unsigned long)actual,(unsigned long)status,rc,result);
    if(result<0||was_removed()||actual>capacity)return -1;
    if(actual){memcpy(data,u->rx_data,actual);*length=actual;}
    return result;
}
