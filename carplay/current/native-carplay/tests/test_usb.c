/* The runner inserts the production backend with host-only header substitution. */
#include "backend-under-test.c"
#include <assert.h>
static struct usbd_connection connection;
static struct usbd_device device;
static struct usbd_desc_node config_node={1},iface_node={2};
static struct usbd_pipe pipes[3]={{0},{1},{2}};
static usbd_device_descriptor_t descriptor={18,0x05ac,0x12a8};
static usbd_configuration_descriptor_t config;
static usbd_descriptors_t iface,eps[4];
static usbd_funcs_t *callbacks;
static unsigned selected,confirmed,duplicate,busy,wrong_generation,bulk_calls,control_calls,exclusive_attaches;
static unsigned partial,timeout_read,overlength,cleanup_error,freed,io_advance;
static unsigned timeouts[8],timeout_count;
static _uint32 status_length,status_value;
static void reset(void)
{
    memset(&iface,0,sizeof(iface));memset(eps,0,sizeof(eps));
    iface.interface.bLength=9;iface.interface.bDescriptorType=4;
    iface.interface.bInterfaceClass=255;iface.interface.bInterfaceSubClass=254;iface.interface.bInterfaceProtocol=2;iface.interface.bInterfaceNumber=1;
    eps[0].endpoint.bLength=7;eps[0].endpoint.bDescriptorType=5;
    eps[1]=eps[0];eps[1].endpoint.bEndpointAddress=0x85;eps[1].endpoint.bmAttributes=2;eps[1].endpoint.wMaxPacketSize=64;
    eps[2]=eps[1];eps[2].endpoint.bEndpointAddress=4;eps[3]=eps[1];
    selected=confirmed=3;duplicate=busy=wrong_generation=bulk_calls=control_calls=exclusive_attaches=0;
    partial=timeout_read=overlength=cleanup_error=freed=io_advance=timeout_count=0;callbacks=NULL;fake_time=1000;
}
static usbd_device_instance_t instance(void)
{ usbd_device_instance_t i={0,2,7,0,1,0};i.config=selected;return i; }
static int f_connect(usbd_connect_parm_t *p,struct usbd_connection **out)
{
    usbd_device_instance_t i=instance();connection.exclusive=p->funcs!=NULL;*out=&connection;
    if (p->funcs) { callbacks=p->funcs;if (wrong_generation) ++i.generation;callbacks->insertion(&connection,&i); }
    return 0;
}
static int f_disconnect(struct usbd_connection *c) { (void)c;callbacks=NULL;return 0; }
static int f_info(struct usbd_connection *c,_uint32 b,usbd_hcd_info_t *h) { (void)c;(void)h;return b?1:0; }
static int f_topology(struct usbd_connection *c,_uint8 b,usbd_bus_topology_t *t) { (void)c;(void)b;memset(t,255,sizeof(*t));t->ports[2].upstream_devno=0;return 0; }
static int f_attach(struct usbd_connection *c,usbd_device_instance_t *i,size_t n,struct usbd_device **out)
{ (void)n;if (c->exclusive) { ++exclusive_attaches;if (busy) return EBUSY; }*i=instance();*out=&device;return 0; }
static int f_detach(struct usbd_device *d) { (void)d;return 0; }
static usbd_device_descriptor_t *f_device(struct usbd_device *d,struct usbd_desc_node **n) { (void)d;(void)n;return &descriptor; }
static usbd_configuration_descriptor_t *f_configuration(struct usbd_device *d,_uint8 value,struct usbd_desc_node **n) { (void)d;assert(value==selected);config.bConfigurationValue=selected;*n=&config_node;return &config; }
static usbd_descriptors_t *f_parse(struct usbd_device *d,struct usbd_desc_node *n,_uint8 kind,int index,struct usbd_desc_node **out)
{
    (void)d;if (kind==4 && n==&config_node && !index && selected==3) { if (out) *out=&iface_node;return &iface; }
    if (kind==5 && n==&iface_node && index<(duplicate?4:3)) return &eps[index];return NULL;
}
static int f_open(struct usbd_device *d,usbd_descriptors_t *e,struct usbd_pipe **p) { (void)d;*p=&pipes[e->endpoint.bEndpointAddress==0?0:e->endpoint.bEndpointAddress&128?1:2];return 0; }
static int f_close(struct usbd_pipe *p) { (void)p;return cleanup_error?EIO:0; }
static int f_abort(struct usbd_pipe *p) { (void)p;return 0; }
static struct usbd_urb *f_alloc_urb(struct usbd_urb *p) { (void)p;return calloc(1,sizeof(*p)); }
static struct usbd_urb *f_free_urb(struct usbd_urb *p) { ++freed;free(p);return NULL; }
static void *f_alloc(size_t n) { return malloc(n); }
static void f_free(void *p) { ++freed;free(p); }
static int f_bulk(struct usbd_urb *u,_uint32 direction,void *buffer,_uint32 length) { ++bulk_calls;u->direction=direction;u->length=length;u->buffer=buffer;return 0; }
static int f_control(struct usbd_urb *u,_uint32 flags,_uint16 request,_uint16 type,_uint16 value,_uint16 index,void *buffer,_uint32 length)
{ assert(flags==URB_DIR_IN && request==8 && !type && !value && !index && length==1);++control_calls;u->buffer=buffer;u->length=length;return 0; }
static int f_io(struct usbd_urb *u,struct usbd_pipe *p,void (*cb)(struct usbd_urb *,struct usbd_pipe *,void *),void *context,_uint32 timeout)
{
    (void)context;assert(!cb && timeout && timeout<=2000);status_value=USBD_STATUS_CMP;status_length=u->length;
    if (!p->kind) { ((unsigned char *)u->buffer)[0]=(unsigned char)confirmed;return 0; }
    if (timeout_count<8) timeouts[timeout_count++]=timeout;fake_time+=io_advance;
    if (partial && p->kind==2 && status_length) --status_length;
    if (p->kind==1) { memset(u->buffer,0x42,u->length);if (overlength) ++status_length;
        if (timeout_read) { status_length=2;status_value=USBD_STATUS_TIMEOUT;return ETIMEDOUT; } }
    return 0;
}
static int f_status(struct usbd_urb *u,_uint32 *status,_uint32 *length) { (void)u;*status=status_value;*length=status_length;return 0; }
static void *dlopen(const char *name,int flags) { (void)name;(void)flags;return &connection; }
static int dlclose(void *p) { (void)p;return 0; }
static void *dlsym(void *lib,const char *name)
{
    (void)lib;
#define SYMBOL(n,f) if (!strcmp(name,n)) return (void *)f
    SYMBOL("usbd_connect",f_connect);SYMBOL("usbd_disconnect",f_disconnect);SYMBOL("usbd_hcd_ext_info",f_info);SYMBOL("usbd_topology_ext",f_topology);
    SYMBOL("usbd_attach",f_attach);SYMBOL("usbd_detach",f_detach);SYMBOL("usbd_device_descriptor",f_device);SYMBOL("usbd_configuration_descriptor",f_configuration);
    SYMBOL("usbd_parse_descriptors",f_parse);SYMBOL("usbd_open_pipe",f_open);SYMBOL("usbd_close_pipe",f_close);SYMBOL("usbd_abort_pipe",f_abort);
    SYMBOL("usbd_alloc_urb",f_alloc_urb);SYMBOL("usbd_free_urb",f_free_urb);SYMBOL("usbd_alloc",f_alloc);SYMBOL("usbd_free",f_free);
    SYMBOL("usbd_setup_bulk",f_bulk);SYMBOL("usbd_setup_vendor",f_control);SYMBOL("usbd_io",f_io);SYMBOL("usbd_urb_status",f_status);
#undef SYMBOL
    return NULL;
}
int main(void)
{
    struct cp_usb_info info;struct cp_usb *u;char error[160];unsigned char data[16384];size_t length;
    reset();selected=2;assert(!cp_usb_inspect(&info,error,sizeof(error)) && !info.eligible);assert(!cp_usb_open(&info,error,sizeof(error)));assert(!exclusive_attaches && !control_calls && !bulk_calls);
    reset();assert(!cp_usb_inspect(&info,error,sizeof(error)) && info.eligible);u=cp_usb_open(&info,error,sizeof(error));assert(u && control_calls==1 && !bulk_calls);
    memset(data,1,sizeof(data));assert(!cp_usb_write(u,data,64,500) && bulk_calls==2);cp_usb_close(u);assert(freed==2);
    reset();assert(!cp_usb_inspect(&info,error,sizeof(error)));confirmed=2;assert(!cp_usb_open(&info,error,sizeof(error)) && !bulk_calls && freed==2);
    reset();assert(!cp_usb_inspect(&info,error,sizeof(error)));busy=1;assert(!cp_usb_open(&info,error,sizeof(error)) && exclusive_attaches==1 && !control_calls);
    reset();assert(!cp_usb_inspect(&info,error,sizeof(error)));wrong_generation=1;assert(!cp_usb_open(&info,error,sizeof(error)) && !exclusive_attaches);
    reset();duplicate=1;assert(cp_usb_inspect(&info,error,sizeof(error))<0 && !bulk_calls);
    reset();assert(!cp_usb_inspect(&info,error,sizeof(error)));u=cp_usb_open(&info,error,sizeof(error));assert(u);partial=1;assert(cp_usb_write(u,data,64,500)<0 && bulk_calls==1);cp_usb_close(u);
    reset();assert(!cp_usb_inspect(&info,error,sizeof(error)));u=cp_usb_open(&info,error,sizeof(error));assert(u);timeout_read=1;assert(cp_usb_read(u,data,64,&length,500)==1 && length==2 && data[0]==0x42);cp_usb_close(u);
    reset();assert(!cp_usb_inspect(&info,error,sizeof(error)));u=cp_usb_open(&info,error,sizeof(error));assert(u);overlength=1;length=9;assert(cp_usb_read(u,data,64,&length,500)<0 && !length);cp_usb_close(u);
    reset();assert(!cp_usb_inspect(&info,error,sizeof(error)));u=cp_usb_open(&info,error,sizeof(error));assert(u);{ usbd_device_instance_t i=instance();callbacks->removal(&connection,&i); }assert(cp_usb_write(u,data,64,500)<0 && !bulk_calls);cp_usb_close(u);
    reset();assert(!cp_usb_inspect(&info,error,sizeof(error)));u=cp_usb_open(&info,error,sizeof(error));assert(u);io_advance=300;assert(cp_usb_write(u,data,sizeof(data),500)<0 && bulk_calls==3 && timeout_count==2 && timeouts[0]==500 && timeouts[1]==200);cp_usb_close(u);
    reset();assert(!cp_usb_inspect(&info,error,sizeof(error)));u=cp_usb_open(&info,error,sizeof(error));assert(u);cleanup_error=1;cp_usb_close(u);assert(!freed);
    puts("PASS usb_semantic_cases=12 qnx_abi_tested=0 real_usb_tested=0");return 0;
}
