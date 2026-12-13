#define _POSIX_C_SOURCE 200112L
#define _QNX_SOURCE 1
#include "panel_sample.h"
/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_PHONE_LINK_H
#define MMI_PHONE_LINK_H
#include <stddef.h>
#include <stdint.h>
struct mmi_ncm_interface {
 unsigned configuration,control,data,alternate,in_endpoint,out_endpoint;
 unsigned in_packet,out_packet,mac_string,usbmux_interface,data_protocol,apple_ethernet;
 unsigned notification_in,control_string,data_string,carplay_label,ncm_caps;
};
struct mmi_mux_interface {
 unsigned configuration,number,in_endpoint,out_endpoint,in_packet,out_packet,interfaces;
};
#define MMI_MAX_NCM_FUNCTIONS 16
struct mmi_phone_config {
 struct mmi_mux_interface mux;
 struct mmi_ncm_interface networks[MMI_MAX_NCM_FUNCTIONS];
 unsigned count;
};
/* Parse each CDC Union under its own control interface. Return 0 for a
 * structurally valid configuration, including one with no USB network. */
int mmi_decode_phone_config(const unsigned char *,size_t,struct mmi_phone_config *);
/* Complete raw USB configuration, including its functional descriptors. */
int mmi_ncm_configuration(const unsigned char *,size_t,struct mmi_ncm_interface *);
int mmi_phone_configuration(const unsigned char *,size_t,struct mmi_ncm_interface *,struct mmi_mux_interface *);
int mmi_prefer_mux(const struct mmi_mux_interface *,const struct mmi_mux_interface *,unsigned active);
void mmi_consider_ncm(const struct mmi_ncm_interface *,struct mmi_ncm_interface *best,unsigned *matches);
struct mmi_phone_snapshot {
 unsigned phones,bus,address,generation,bcd,configuration;
 unsigned char serial[252];size_t serial_length;
 int network_present;struct mmi_ncm_interface network;
 struct mmi_mux_interface mux;
 unsigned layout_unresolved;
};
struct mmi_mode_reply { int submitted,completed;unsigned actual,value; };
struct mmi_phone_ops {
 void *context;
 int (*snapshot)(void *,struct mmi_phone_snapshot *);
 int (*reservation_and_no_owners)(void *,const struct mmi_phone_snapshot *);
 int (*request_mode4)(void *,const struct mmi_phone_snapshot *,struct mmi_mode_reply *);
 uint64_t (*now)(void *);
 void (*wait)(void *,unsigned);
};
enum mmi_phone_result { MMI_PHONE_NETWORK=0,MMI_PHONE_ABSENT=10,MMI_PHONE_IDENTITY=11,
 MMI_PHONE_OWNED=12,MMI_PHONE_CHANGED=13,MMI_PHONE_DENIED=14,MMI_PHONE_REQUEST=15,
 MMI_PHONE_TIMEOUT=16,MMI_PHONE_CLOCK=17,MMI_PHONE_QUERY=18,MMI_PHONE_LAYOUT=19,MMI_PHONE_FULL_SPEED=20 };
struct mmi_phone_run { unsigned requests,observations;int mutation_submitted,ambiguous_reply;struct mmi_phone_snapshot phone; };
/* At most one mode request. No reset, force claim, SET_CONFIGURATION or kill. */
int mmi_phone_mode4(const struct mmi_phone_ops *,unsigned,struct mmi_phone_run *);
#endif

/* SPDX-License-Identifier: GPL-3.0-only. Bounded Apple mode transition.
 * The platform adapter is combined with the tested portable policy at build.
 * Only --switch-mode4 mutates USB, and only after the reservation/owner guard.
 */
#define _POSIX_C_SOURCE 200112L
#define _QNX_SOURCE 1

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/usbdi.h>
#include <dlfcn.h>
#include <time.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
struct api {
    int (*open_pipe)(struct usbd_device *,usbd_descriptors_t *,struct usbd_pipe **);
    int (*close_pipe)(struct usbd_pipe *);
    int (*abort_pipe)(struct usbd_pipe *);
    struct usbd_urb *(*alloc_urb)(struct usbd_urb *);
    struct usbd_urb *(*free_urb)(struct usbd_urb *);
    void *(*alloc)(size_t);
    void (*free)(void *);
    int (*setup)(struct usbd_urb *,_uint32,_uint16,_uint16,_uint16,_uint16,void *,_uint32);
    int (*io)(struct usbd_urb *,struct usbd_pipe *,void (*)(struct usbd_urb *,struct usbd_pipe *,void *),void *,_uint32);
    int (*status)(struct usbd_urb *,_uint32 *,_uint32 *);
    int (*connect)(usbd_connect_parm_t *, struct usbd_connection **);
    int (*disconnect)(struct usbd_connection *);
    int (*info)(struct usbd_connection *, _uint32, usbd_hcd_info_t *);
    int (*topology)(struct usbd_connection *, _uint8, usbd_bus_topology_t *);
    int (*attach)(struct usbd_connection *, usbd_device_instance_t *, size_t, struct usbd_device **);
    int (*detach)(struct usbd_device *);
    usbd_device_descriptor_t *(*device)(struct usbd_device *, struct usbd_desc_node **);
    usbd_descriptors_t *(*parse)(struct usbd_device *, struct usbd_desc_node *, _uint8, int, struct usbd_desc_node **);
};
struct descriptor_catalog {
 struct mmi_mux_interface mux[8];
 struct mmi_ncm_interface best;
 unsigned matches, incomplete;
};
struct context {
 struct api a;void *library;unsigned selected_from,selected_to;
 int catalog_valid,mode_request_sent;
 struct mmi_phone_snapshot catalog_phone;
 unsigned catalog_count,catalog_mode_size;unsigned char catalog_mode[4];
 struct descriptor_catalog catalog;
};
struct ep0 {struct context *c;struct usbd_device *device;struct usbd_pipe *pipe;struct usbd_urb *urb;unsigned char *buffer;unsigned language;};

/* SPDX-License-Identifier: GPL-3.0-only */

#include <string.h>
struct iface {
 unsigned number, alternate, klass, subclass, protocol, string_index, declared, seen;
 unsigned ins, outs, in_ep, out_ep, in_mps, out_mps, notification_in;
 unsigned have_union, slave, have_eth, mac, have_ncm, ncm_caps;
};
static unsigned le16(const unsigned char *p){return (unsigned)p[0]|((unsigned)p[1]<<8);}
static int is_ncm_control(const struct iface *f){
 return f->klass==2 && f->subclass==13 && f->protocol==0 && f->alternate==0;
}
static int supported_bulk_pair(const struct iface *f){
 return f->declared==2 && f->ins==1 && f->outs==1 &&
        (f->in_mps==64 || f->in_mps==512) && (f->out_mps==64 || f->out_mps==512);
}
int mmi_decode_phone_config(const unsigned char *p,size_t n,struct mmi_phone_config *cfg){
 struct iface ifaces[64], *f=NULL;
 unsigned count=0, unique=0, has_apple_ethernet=0, i,j;
 size_t at;
 if(!cfg)return -1;
 memset(cfg,0,sizeof *cfg);
 if(!p || n<9 || n>4096 || p[0]!=9 || p[1]!=2 || le16(p+2)!=n || !p[5])return -1;
 memset(ifaces,0,sizeof ifaces);
 for(at=9;at<n;at+=p[at]){
  const unsigned char *d=p+at;
  unsigned length=d[0];
  if(n-at<2 || length<2 || length>n-at)return -1;
  if(d[1]==4){
   if(length!=9 || count==64)return -1;
   for(i=0;i<count;i++)if(ifaces[i].number==d[2] && ifaces[i].alternate==d[3])return -1;
   f=&ifaces[count++];f->number=d[2];f->alternate=d[3];f->declared=d[4];
   f->klass=d[5];f->subclass=d[6];f->protocol=d[7];f->string_index=d[8];
   if(f->klass==255 && f->subclass==253 && f->protocol==1)has_apple_ethernet=1;
  }else if(d[1]==5){
   unsigned ep,kind,mps;
   if(!f || length<7)return -1;
   ep=d[2];kind=d[3]&3;mps=le16(d+4)&2047;
   if(!(ep&15) || (ep&0x70) || !mps || mps>1024)return -1;
   f->seen++;
   if(kind==2){
    if(ep&128){f->ins++;f->in_ep=ep;f->in_mps=mps;}
    else{f->outs++;f->out_ep=ep;f->out_mps=mps;}
   }else if(kind==3 && (ep&128) && is_ncm_control(f)){
    if(f->notification_in)return -1;
    f->notification_in=ep;
   }
  }else if(d[1]==0x24 && f && is_ncm_control(f)){
   if(length<3)return -1;
   switch(d[2]){
    case 6:
     if(length!=5 || f->have_union++ || d[3]!=f->number || d[4]==f->number)return -1;
     f->slave=d[4];break;
    case 0x1a:
     if(length<6 || f->have_ncm++)return -1;
     f->ncm_caps=d[5];
     break;
    case 0x0f:
     if(length<13 || f->have_eth++ || !d[3])return -1;
     f->mac=d[3];break;
   }
  }
 }
 for(i=0;i<count;i++){
  f=&ifaces[i];if(f->seen!=f->declared)return -1;
  for(j=0;j<i;j++)if(ifaces[j].number==f->number)break;
  if(j==i)unique++;
  if(f->klass==255 && f->subclass==254 && f->protocol==2 && !f->alternate){
   struct mmi_mux_interface *m=&cfg->mux;
   if(m->configuration || !supported_bulk_pair(f))return -1;
   m->configuration=p[5];m->number=f->number;m->interfaces=p[4];
   m->in_endpoint=f->in_ep;m->out_endpoint=f->out_ep;m->in_packet=f->in_mps;m->out_packet=f->out_mps;
  }
 }
 if(unique!=p[4])return -1;
 if(!cfg->mux.configuration)return 0;
 for(i=0;i<count;i++){
  const struct iface *ctrl=&ifaces[i];int linked_data=0;
  if(!is_ncm_control(ctrl))continue;
  if(!ctrl->have_union || !ctrl->have_eth || !ctrl->have_ncm)return -1;
  for(j=0;j<i;j++)if(is_ncm_control(&ifaces[j]) && ifaces[j].slave==ctrl->slave)return -1;
  for(j=0;j<count;j++){
   const struct iface *data=&ifaces[j];struct mmi_ncm_interface *net;
   if(data->number!=ctrl->slave || data->klass!=10 || data->subclass!=0 || !data->alternate)continue;
   linked_data=1;
   if(data->protocol>1)continue;
   if(!supported_bulk_pair(data) || cfg->count>=MMI_MAX_NCM_FUNCTIONS)return -1;
   net=&cfg->networks[cfg->count++];
   net->configuration=p[5];net->control=ctrl->number;net->data=data->number;net->alternate=data->alternate;
   net->in_endpoint=data->in_ep;net->out_endpoint=data->out_ep;net->in_packet=data->in_mps;net->out_packet=data->out_mps;
   net->mac_string=ctrl->mac;net->usbmux_interface=cfg->mux.number;net->data_protocol=data->protocol;
   net->apple_ethernet=has_apple_ethernet;net->notification_in=ctrl->notification_in;
   net->control_string=ctrl->string_index;net->data_string=data->string_index;net->ncm_caps=ctrl->ncm_caps;
  }
  if(!linked_data)return -1;
 }
 return 0;
}
/* Field comparison with r7c. Apply only to the exact unlabelled pair from
 * configuration 6. An explicit label and all other layouts retain normal ranking. */
static int field_sibling(const struct mmi_phone_config *cfg){
 unsigned i;int first=-1,second=-1;
 if(cfg->count!=2||cfg->mux.configuration!=6||cfg->mux.number!=1)return -1;
 for(i=0;i<cfg->count;i++){
  const struct mmi_ncm_interface *n=&cfg->networks[i];
  if(n->configuration!=6||!n->apple_ethernet||n->carplay_label||n->alternate!=1||
     n->in_packet!=512||n->out_packet!=512)return -1;
  if(n->control==3&&n->data==4&&n->in_endpoint==0x88&&n->out_endpoint==6&&n->notification_in==0x87)first=(int)i;
  if(n->control==5&&n->data==6&&n->in_endpoint==0x89&&n->out_endpoint==7&&!n->notification_in)second=(int)i;
 }
 return first>=0?second:-1;
}
static void consider_config(const struct mmi_phone_config *cfg,int sibling,struct mmi_ncm_interface *out,unsigned *matches){
 unsigned i;
 for(i=0;i<cfg->count;i++)
  if(sibling<0||(int)i==sibling)mmi_consider_ncm(&cfg->networks[i],out,matches);
}
int mmi_phone_configuration(const unsigned char *p,size_t n,struct mmi_ncm_interface *out,struct mmi_mux_interface *mux){
 struct mmi_phone_config cfg;unsigned matches=0;
 if(!out || !mux)return -1;
 memset(out,0,sizeof *out);
 memset(mux,0,sizeof *mux);
 if(mmi_decode_phone_config(p,n,&cfg))return -1;
 *mux=cfg.mux;
 consider_config(&cfg,field_sibling(&cfg),out,&matches);
 return (int)matches;
}
int mmi_ncm_configuration(const unsigned char *p,size_t n,struct mmi_ncm_interface *out){
 struct mmi_mux_interface mux;
 return mmi_phone_configuration(p,n,out,&mux);
}
int mmi_prefer_mux(const struct mmi_mux_interface *next,const struct mmi_mux_interface *chosen,unsigned active){
 if(!next->configuration)return 0;
 if(!chosen->configuration)return 1;
 if(next->configuration==active||chosen->configuration==active)return next->configuration==active;
 if(next->interfaces!=chosen->interfaces)return next->interfaces<chosen->interfaces;
 return next->configuration<chosen->configuration;
}
static unsigned ncm_priority(const struct mmi_ncm_interface *net){
 return (net->carplay_label ? 4U : 0U) + (net->apple_ethernet ? 2U : 0U) + (net->notification_in ? 1U : 0U);
}
void mmi_consider_ncm(const struct mmi_ncm_interface *next,struct mmi_ncm_interface *best,unsigned *matches){
 if(!*matches||ncm_priority(next)>ncm_priority(best)){
  *best=*next;*matches=1;
 }else if(ncm_priority(next)==ncm_priority(best)){
  ++*matches;
 }
}
static int identity(const struct mmi_phone_snapshot *a,const struct mmi_phone_snapshot *b){
 return a->serial_length&&a->serial_length<=sizeof a->serial&&a->serial_length==b->serial_length&&a->bcd==b->bcd&&!memcmp(a->serial,b->serial,a->serial_length);
}
static int limited_link(const struct mmi_phone_snapshot *s){
 return !s->network_present && s->bus==1 && s->mux.in_packet==64 && s->mux.out_packet==64;
}
int mmi_phone_mode4(const struct mmi_phone_ops *o,unsigned timeout,struct mmi_phone_run *run){
 struct mmi_phone_snapshot first,current;struct mmi_mode_reply reply;uint64_t initial,start,now;unsigned attempts;
 if(!o||!run||!o->snapshot||!o->reservation_and_no_owners||!o->request_mode4||!o->now||!o->wait||!timeout||timeout>40000)return MMI_PHONE_QUERY;
 memset(run,0,sizeof *run);memset(&first,0,sizeof first);
 initial=o->now(o->context);if(!initial)return MMI_PHONE_CLOCK;
 if(o->snapshot(o->context,&first))return MMI_PHONE_QUERY;
 if(first.phones!=1)return MMI_PHONE_ABSENT;
 if(!first.serial_length||first.serial_length>sizeof first.serial)return MMI_PHONE_IDENTITY;
 run->phone=first;
 if(limited_link(&first)){
  /* K0742 OHCI and 64-byte Apple bulk endpoints. Observe one physical
   * replug to the EHCI path. Never try to force a bus speed by reset. */
  puts("usb_link=full controller=1 action=wait_for_high_speed use=ami_usb_lightning");
  for(attempts=0;attempts<10;attempts++){
   now=o->now(o->context);if(!now||now<initial)return MMI_PHONE_CLOCK;
   if(now-initial>=20000)break;
   o->wait(o->context,1500);memset(&current,0,sizeof current);
   if(o->snapshot(o->context,&current)||!current.phones)continue;
   if(current.phones!=1||!identity(&first,&current))return MMI_PHONE_CHANGED;
   if(current.network_present){run->phone=current;return MMI_PHONE_NETWORK;}
   if(current.bus==0&&current.mux.in_packet==512&&current.mux.out_packet==512){
    first=current;run->phone=first;puts("usb_link=recovered_high");break;
   }
  }
  if(limited_link(&first))return MMI_PHONE_FULL_SPEED;
 }
 if(first.network_present){run->phone=first;return MMI_PHONE_NETWORK;}
 if(first.layout_unresolved)return MMI_PHONE_LAYOUT;
 if(o->reservation_and_no_owners(o->context,&first))return MMI_PHONE_OWNED;
 memset(&current,0,sizeof current);
 if(o->snapshot(o->context,&current))return MMI_PHONE_QUERY;
 if(current.phones!=1||!identity(&first,&current)||first.bus!=current.bus||first.address!=current.address||first.generation!=current.generation)return MMI_PHONE_CHANGED;
 if(current.network_present){run->phone=current;return MMI_PHONE_NETWORK;}
 if(current.layout_unresolved){run->phone=current;return MMI_PHONE_LAYOUT;}
 now=o->now(o->context);if(!now||now<initial)return MMI_PHONE_CLOCK;
 memset(&reply,0,sizeof reply);run->requests=1;
 if(o->request_mode4(o->context,&current,&reply)&&!reply.submitted)return MMI_PHONE_REQUEST;
 run->mutation_submitted=reply.submitted;
 if(!reply.submitted)return MMI_PHONE_REQUEST;
 if(reply.completed&&reply.actual==1&&reply.value!=0)return MMI_PHONE_DENIED;
 run->ambiguous_reply=!(reply.completed&&reply.actual==1);
 start=o->now(o->context);
 if(!start||start<initial)return MMI_PHONE_CLOCK;
 for(attempts=0;attempts<40;attempts++){
  now=o->now(o->context);if(now<start)return MMI_PHONE_CLOCK;if(now-start>=timeout)break;
  memset(&current,0,sizeof current);run->observations++;
  if(!o->snapshot(o->context,&current)){
   if(current.phones>1)return MMI_PHONE_CHANGED;
   if(current.phones==1){
    if(first.bus!=current.bus||!identity(&first,&current))return MMI_PHONE_CHANGED;
    run->phone=current;
    if(current.network_present)return MMI_PHONE_NETWORK;
    if(current.layout_unresolved)return MMI_PHONE_LAYOUT;
   }
  }
  o->wait(o->context,1000);
 }
 return MMI_PHONE_TIMEOUT;
}

static int load(struct context *c){
 void *s;c->library=dlopen("/lib/libusbdi.so.2",RTLD_NOW|RTLD_LOCAL);if(!c->library)return -1;
#define FN(field,name) do{s=dlsym(c->library,name);if(!s||sizeof(c->a.field)!=sizeof(s))return -1;memcpy(&c->a.field,&s,sizeof(s));}while(0)
 FN(connect,"usbd_connect");FN(disconnect,"usbd_disconnect");FN(info,"usbd_hcd_ext_info");FN(topology,"usbd_topology_ext");FN(attach,"usbd_attach");FN(detach,"usbd_detach");FN(device,"usbd_device_descriptor");FN(parse,"usbd_parse_descriptors");
 FN(open_pipe,"usbd_open_pipe");FN(close_pipe,"usbd_close_pipe");FN(abort_pipe,"usbd_abort_pipe");FN(alloc_urb,"usbd_alloc_urb");FN(free_urb,"usbd_free_urb");FN(alloc,"usbd_alloc");FN(free,"usbd_free");FN(setup,"usbd_setup_vendor");FN(io,"usbd_io");FN(status,"usbd_urb_status");
#undef FN
 return 0;
}
static int connect_usb(struct context *c,struct usbd_connection **connection){
 usbd_connect_parm_t p;memset(&p,0,sizeof p);p.path="/dev/io-usb/io-usb";p.vusb=USB_VERSION;p.vusbd=USBD_VERSION;p.connect_wait=1;
 return c->a.connect(&p,connection);
}
static void close_ep0(struct ep0 *e){
 int clean=0;
 if(e->pipe){clean|=e->c->a.abort_pipe(e->pipe);clean|=e->c->a.close_pipe(e->pipe);}
 /* An uncertain DMA completion retains the allocation until process exit.
  * The library stays loaded for this one-shot controller's entire lifetime. */
 if(!clean){if(e->urb)e->c->a.free_urb(e->urb);if(e->buffer)e->c->a.free(e->buffer);}
 else puts("ep0_cleanup=retained_until_process_exit");
}
static int open_ep0(struct context *c,struct usbd_device *d,struct ep0 *e){
 usbd_descriptors_t *descriptor;memset(e,0,sizeof *e);e->c=c;e->device=d;
 descriptor=c->a.parse(d,NULL,1,0,NULL);if(!descriptor||descriptor->device.bDescriptorType!=1||descriptor->device.bLength<18)return -1;
 if(c->a.open_pipe(d,descriptor,&e->pipe)||!e->pipe)return -1;
 e->urb=c->a.alloc_urb(NULL);e->buffer=c->a.alloc(4096);
 if(!e->urb||!e->buffer){close_ep0(e);return -1;}return 0;
}
static int control(struct ep0 *e,unsigned request,unsigned type,unsigned value,unsigned index,unsigned length,unsigned *actual,int *submitted){
 _uint32 state=0,n=0;int rc;
 if(!length||length>4096)return -1;memset(e->buffer,0,4096);*actual=0;
 if(e->c->a.setup(e->urb,URB_DIR_IN|URB_SHORT_XFER_OK,(_uint16)request,(_uint16)type,(_uint16)value,(_uint16)index,e->buffer,(_uint32)length))return -1;
 if(submitted)*submitted=1;
 rc=e->c->a.io(e->urb,e->pipe,NULL,NULL,1000);
 if(e->c->a.status(e->urb,&state,&n)||n>length)return -1;*actual=(unsigned)n;
 if((request==0x52||request==0x45)&&rc)
  printf("usb_control_error request=%u rc=%d status=0x%08lx transferred=%u\n",request,rc,(unsigned long)state,(unsigned)n);
 if(rc||(state&USBD_URB_STATUS_MASK)!=USBD_STATUS_CMP||(state&USBD_USB_STATUS_MASK))return -1;
 return 0;
}
static int serial(struct ep0 *e,unsigned index,struct mmi_phone_snapshot *p){
 unsigned n,lang;
 if(!index||control(e,6,0,0x300,0,255,&n,NULL)||n<4||e->buffer[0]!=n||e->buffer[1]!=3)return -1;
 lang=(unsigned)e->buffer[2]|((unsigned)e->buffer[3]<<8);
 e->language=lang;
 if(control(e,6,0,0x300|index,lang,255,&n,NULL)||n<4||n>254||n&1||e->buffer[0]!=n||e->buffer[1]!=3)return -1;
 p->serial_length=n-2;memcpy(p->serial,e->buffer+2,p->serial_length);return 0;
}
static int carplay_interface_label(struct ep0 *e,unsigned index){
 char label[128];unsigned n,i;
 if(!index||!e->language||control(e,6,0,0x300|index,e->language,255,&n,NULL)||
    n<4||n>254||(n&1)||e->buffer[0]!=n||e->buffer[1]!=3)return 0;
 for(i=2;i<n;i+=2){
  unsigned ch=e->buffer[i];
  if(e->buffer[i+1]||ch<32||ch>126)return 0;
  label[(i-2)/2]=(char)(ch>='A'&&ch<='Z'?ch-'A'+'a':ch);
 }
 label[(n-2)/2]=0;
 return strstr(label,"carplay")!=NULL;
}
static int read_config(struct ep0 *e,unsigned index,struct mmi_phone_config *cfg){
 unsigned n,total,j;int rc;
 if(control(e,6,0,0x200|index,0,9,&n,NULL)||n!=9||e->buffer[0]!=9||e->buffer[1]!=2){
  printf("snapshot_failure=config_header index=%u\n",index);return -1;
 }
 total=le16(e->buffer+2);
 if(total<9||total>4096||control(e,6,0,0x200|index,0,total,&n,NULL)||n!=total){
  printf("snapshot_failure=config_body index=%u\n",index);return -1;
 }
 rc=mmi_decode_phone_config(e->buffer,n,cfg);
 printf("config_descriptor index=%u value=%u bytes=%u ncm_parse=%d hex=",index,(unsigned)e->buffer[5],n,rc?-1:(int)cfg->count);
 for(j=0;j<n;j++)printf("%02x",(unsigned)e->buffer[j]);putchar('\n');
 return rc;
}
static void scan_catalog(struct ep0 *e,unsigned configs,struct descriptor_catalog *catalog){
 unsigned i,j,values[8]={0};
 memset(catalog,0,sizeof *catalog);
 for(i=0;i<configs;i++){
  struct mmi_phone_config cfg;
  if(read_config(e,i,&cfg)){catalog->incomplete=1;continue;}
  values[i]=e->buffer[5];
  for(j=0;j<i;j++)if(values[j]==values[i])break;
  if(j<i){
   catalog->incomplete=1;memset(&catalog->mux[j],0,sizeof catalog->mux[j]);continue;
  }
  catalog->mux[i]=cfg.mux;
  for(j=0;j<cfg.count;j++){
   struct mmi_ncm_interface *net=&cfg.networks[j];
   net->carplay_label=carplay_interface_label(e,net->control_string) ||
                      (net->data_string!=net->control_string && carplay_interface_label(e,net->data_string));
   printf("ncm_function configuration=%u control=%u data=%u alternate=%u in=%02x out=%02x notification=%02x apple_ethernet=%u carplay_label=%u\n",
          net->configuration,net->control,net->data,net->alternate,net->in_endpoint,net->out_endpoint,
          net->notification_in,net->apple_ethernet,net->carplay_label);
  }
  {
   int sibling=field_sibling(&cfg);
   if(sibling>=0)puts("ncm_selection_trial=unlabelled_sibling configuration=6 control=5 data=6");
   consider_config(&cfg,sibling,&catalog->best,&catalog->matches);
  }
 }
}
static int phone_data(struct context *c,struct usbd_device *d,usbd_device_instance_t *instance,struct mmi_phone_snapshot *p){
 usbd_device_descriptor_t *desc;struct ep0 e;struct descriptor_catalog catalog;
 unsigned n,i,configs,serial_index,mode_size=0;unsigned char mode[4]={0};int rc=-1;
 desc=c->a.device(d,NULL);if(!desc||desc->bLength<18)return -1;
 p->bus=instance->path;p->address=instance->devno;p->generation=instance->generation;
 if(open_ep0(c,d,&e))return -1;
 if(control(&e,6,0,0x100,0,18,&n,NULL)||n!=18||e.buffer[0]!=18||e.buffer[1]!=1){puts("snapshot_failure=live_device_header");goto done;}
 if(le16(e.buffer+8)!=0x05ac||le16(e.buffer+10)!=0x12a8){puts("snapshot_failure=live_device_identity");goto done;}
 configs=e.buffer[17];serial_index=e.buffer[16];p->bcd=le16(e.buffer+12);
 printf("device_configuration_count cached=%u live=%u\n",(unsigned)desc->bNumConfigurations,configs);
 if(!configs||configs>8||control(&e,8,0,0,0,1,&n,NULL)||n!=1)goto done;
 p->configuration=e.buffer[0];
 if(serial(&e,serial_index,p))p->serial_length=0;
 if(!control(&e,0x45,0x40,0,0,4,&n,NULL)&&(n==3||n==4)){
  mode_size=n;memcpy(mode,e.buffer,n);printf("apple_usb_mode_bytes=");
  for(i=0;i<n;i++)printf("%s%u",i?":":"",(unsigned)mode[i]);putchar('\n');
 }else puts("apple_usb_mode=unavailable");
 if(c->catalog_valid && mode_size && c->catalog_mode_size==mode_size && !memcmp(mode,c->catalog_mode,mode_size) &&
    c->catalog_count==configs && c->catalog_phone.bus==p->bus && c->catalog_phone.address==p->address &&
    c->catalog_phone.generation==p->generation && identity(&c->catalog_phone,p)){
  catalog=c->catalog;puts("descriptor_catalog=verified_cache");
 }else{
  c->catalog_valid=0;scan_catalog(&e,configs,&catalog);
  if(!catalog.incomplete && p->serial_length && mode_size && (!c->mode_request_sent || catalog.matches)){
   c->catalog=catalog;c->catalog_phone=*p;c->catalog_count=configs;
   memcpy(c->catalog_mode,mode,mode_size);c->catalog_mode_size=mode_size;c->catalog_valid=1;
  }
 }
 for(i=0;i<configs;i++)if(mmi_prefer_mux(&catalog.mux[i],&p->mux,p->configuration))p->mux=catalog.mux[i];
 p->network=catalog.best;p->layout_unresolved=catalog.incomplete||catalog.matches>1;
 p->network_present=!p->layout_unresolved&&catalog.matches==1;
 printf("descriptor_selection best_matches=%u incomplete=%u mux_configuration=%u ncm_configuration=%u ncm_control=%u ncm_data=%u\n",
        catalog.matches,catalog.incomplete,p->mux.configuration,p->network_present?p->network.configuration:0,
        p->network_present?p->network.control:0,p->network_present?p->network.data:0);
 rc=0;
done:close_ep0(&e);return rc;
}
static int take_snapshot(void *v,struct mmi_phone_snapshot *p){
 struct context *c=v;struct usbd_connection *connection=NULL;unsigned bus,address;int result=0;
 memset(p,0,sizeof *p);if(connect_usb(c,&connection)||!connection)return -1;
 for(bus=0;bus<8;bus++){
  usbd_hcd_info_t info;usbd_bus_topology_t tree;memset(&info,0,sizeof info);if(c->a.info(connection,bus,&info))continue;
  memset(&tree,0xff,sizeof tree);if(c->a.topology(connection,(_uint8)bus,&tree)){result=-1;break;}
  for(address=1;address<64;address++){
   struct usbd_device *d=NULL;usbd_device_instance_t instance;usbd_device_descriptor_t *desc;
   if(tree.ports[address].upstream_devno==0xff)continue;
   memset(&instance,0xff,sizeof instance);instance.path=(_uint8)bus;instance.devno=(_uint8)address;
   if(c->a.attach(connection,&instance,0,&d)||!d){result=-1;continue;}
   desc=c->a.device(d,NULL);
   if(desc&&desc->bLength>=18&&desc->idVendor==0x05ac&&desc->idProduct==0x12a8){
    p->phones++;if(p->phones==1&&phone_data(c,d,&instance,p))result=-1;
    if(p->phones==1&&!result)
     printf("usb_link controller=%u speed_code=%u mux_in=%u mux_out=%u\n",(unsigned)tree.ports[address].upstream_hc,(unsigned)tree.ports[address].upstream_port_speed,p->mux.in_packet,p->mux.out_packet);
   }
   if(c->a.detach(d))result=-1;
  }
 }
 if(c->a.disconnect(connection))result=-1;
 printf("phone_snapshot phones=%u bus=%u address=%u generation=%u configuration=%u serial_verified=%u ncm=%d snapshot_rc=%d\n",p->phones,p->bus,p->address,p->generation,p->configuration,p->serial_length!=0,p->network_present,result);fflush(stdout);
 return result;
}
static uint32_t crc_byte(uint32_t c,unsigned char b){unsigned i;c^=(uint32_t)b<<24;for(i=0;i<8;i++)c=(c<<1)^((c&0x80000000UL)?0x04c11db7UL:0);return c;}
static int reserved(void){
 struct stat a,b;FILE *f;char real[1024];uint32_t crc=0;unsigned long n=0,t;int ch;
 const char *name="/mnt/efs-system/etc/umass-enum.cfg";
 if(lstat(name,&a)||!S_ISREG(a.st_mode)||!realpath(name,real)||strcmp(real,name))return -1;
 f=fopen(name,"rb");if(!f)return -1;
 while((ch=fgetc(f))!=EOF){if(++n>6000){fclose(f);return -1;}crc=crc_byte(crc,(unsigned char)ch);}
 if(ferror(f)){fclose(f);return -1;}fclose(f);for(t=n;t;t>>=8)crc=crc_byte(crc,(unsigned char)t);crc=~crc;
 if(lstat(name,&b)||a.st_ino!=b.st_ino||a.st_dev!=b.st_dev)return -1;
 return !((crc==2960334207UL&&n==5019)||(crc==1782108423UL&&n==4994));
}
static int owners_absent(void){
 FILE *f;char line[4096],name[512],cmd[96];unsigned long ids[32],id;unsigned count=0,i,j;int rc;
 f=popen("pidin -F '%a %N'","r");if(!f)return -1;
 while(fgets(line,sizeof line,f)){
  if(!strchr(line,'\n')&&!feof(f)){pclose(f);return -1;}
  if(sscanf(line,"%lu %511s",&id,name)!=2)continue;
  {const char *last=strrchr(name,'/');last=last?last+1:name;if(strcmp(last,"io-audio")&&strcmp(last,"io-fs-media"))continue;}
  if(!id||id>0x7fffffffUL||count==32){pclose(f);return -1;}
  for(j=0;j<count;j++)if(ids[j]==id)break;if(j==count)ids[count++]=id;
 }
 rc=ferror(f);if(pclose(f)||rc||!count)return -1;
 for(i=0;i<count;i++){
  int seen=0,bad=0;snprintf(cmd,sizeof cmd,"pidin -p %lu -faNA",ids[i]);f=popen(cmd,"r");if(!f)return -1;
  while(fgets(line,sizeof line,f)){
   if(!strchr(line,'\n')&&!feof(f))bad=1;
   if(strstr(line,"couldn't")||strstr(line,"fault")||strstr(line,"failed"))bad=1;
   if(strstr(line,"io-audio")||strstr(line,"io-fs-media"))seen=1;
   if((strstr(line,"io-audio")&&strstr(line,"-dipod"))||(strstr(line,"io-fs-media")&&strstr(line,"transport=usb")))bad=1;
  }
  if(ferror(f))bad=1;rc=pclose(f);if(rc||bad||!seen)return -1;
 }
 return 0;
}
static int guard(void *v,const struct mmi_phone_snapshot *p){
 (void)v;(void)p;
 if(reserved()||owners_absent()){puts("mode_switch=blocked_original_policy_or_owners");return -1;}
 sleep(2);if(reserved()||owners_absent())return -1;
 puts("reservation_and_original_owners_guard=passed");return 0;
}
static int request_mode4(void *v,const struct mmi_phone_snapshot *p,struct mmi_mode_reply *reply){
 struct context *c=v;struct usbd_connection *connection=NULL;struct usbd_device *d=NULL;usbd_device_instance_t instance;struct mmi_phone_snapshot current;struct ep0 e;int rc=-1;unsigned n=0;
 if(reserved()||connect_usb(c,&connection)||!connection)return -1;
 memset(&instance,0xff,sizeof instance);instance.path=(_uint8)p->bus;instance.devno=(_uint8)p->address;
 if(c->a.attach(connection,&instance,0,&d)||!d)goto done;
 memset(&current,0,sizeof current);
 if(instance.generation!=p->generation||phone_data(c,d,&instance,&current)||current.bcd!=p->bcd||current.serial_length!=p->serial_length||!p->serial_length||memcmp(current.serial,p->serial,p->serial_length)||current.network_present||current.layout_unresolved)goto done;
 if(open_ep0(c,d,&e))goto done;
 puts("APPLE_MODE4_REQUEST request=0x52 type=0xc0 value=0 index=4 max_attempts=1");fflush(stdout);
 c->catalog_valid=0;c->mode_request_sent=1;
 rc=control(&e,0x52,0x40,0,4,1,&n,&reply->submitted);
 reply->completed=!rc;reply->actual=n;if(!rc&&n==1)reply->value=e.buffer[0];
 printf("APPLE_MODE4_REPLY completed=%d bytes=%u value=%u submitted=%d\n",reply->completed,reply->actual,reply->value,reply->submitted);close_ep0(&e);
done:if(d)c->a.detach(d);if(connection)c->a.disconnect(connection);return rc;
}
static uint64_t now(void *v){struct timespec t;(void)v;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec*1000+(unsigned)t.tv_nsec/1000000;}
static void pause_ms(void *v,unsigned ms){struct timespec t;(void)v;t.tv_sec=ms/1000;t.tv_nsec=(long)(ms%1000)*1000000;nanosleep(&t,NULL);}
/* SPDX-License-Identifier: GPL-3.0-only. Experimental one-session NCM worker.
 * Compiled only into the live USB build. No global driver load, reset or kill.
 */
#ifdef MMI_LIVE_NCM
#include <pthread.h>
#include "ncm_stream.h"
#include "ncm_ntb16.h"
#include "lwip/init.h"
#include "lwip/ip6.h"
#include "lwip/inet_chksum.h"
#include "lwip/netif.h"
#include "lwip/timeouts.h"
#include "lwip/tcp.h"
#include "lwip/priv/nd6_priv.h"
#include "lwip/ethip6.h"
#include "netif/ethernet.h"
#include "qnx_bulk_wait.h"
#include "ncm_parameters.h"
struct bulk {
 struct context *c;struct mmi_phone_snapshot wanted;struct usbd_connection *connection;struct usbd_device *device;
 struct usbd_pipe *in,*out;struct usbd_urb *rx,*tx;unsigned char *rxbuf,*txbuf;
 usbd_device_ident_t filter;usbd_funcs_t funcs;usbd_device_instance_t instance;
 pthread_mutex_t lock;int ready,removed,pending,completed,closing,error;unsigned received,rx_status,tx_timeouts;
 struct bulk_wait tx_wait;
 struct ncm_parameters ntb;
 int rx_reported;
 int (*setup_bulk)(struct usbd_urb *,_uint32,void *,_uint32);
};
static struct bulk *active_bulk;
static int same_instance(struct bulk *b,usbd_device_instance_t *i){return i->path==b->wanted.bus&&i->devno==b->wanted.address&&i->generation==b->wanted.generation;}
static void bulk_inserted(struct usbd_connection *c,usbd_device_instance_t *i){
 struct bulk *b=active_bulk;(void)c;if(!b)return;
 pthread_mutex_lock(&b->lock);
 if(!b->closing&&same_instance(b,i)&&i->config==b->wanted.network.configuration&&i->iface==b->wanted.network.data&&i->alternate==b->wanted.network.alternate){b->instance=*i;b->ready=1;}
 pthread_mutex_unlock(&b->lock);
}
static void bulk_removed(struct usbd_connection *c,usbd_device_instance_t *i){
 struct bulk *b=active_bulk;(void)c;if(!b)return;pthread_mutex_lock(&b->lock);if(same_instance(b,i))b->removed=1;pthread_mutex_unlock(&b->lock);
}
static void bulk_received(struct usbd_urb *urb,struct usbd_pipe *pipe,void *v){
 struct bulk *b=v;_uint32 status=0,n=0;int result;(void)pipe;result=b->c->a.status(urb,&status,&n);
 pthread_mutex_lock(&b->lock);b->received=(unsigned)n;b->rx_status=(unsigned)status;b->error=result;b->completed=1;pthread_mutex_unlock(&b->lock);
}
static int detached(struct bulk *b){int gone;pthread_mutex_lock(&b->lock);gone=b->removed||b->closing;pthread_mutex_unlock(&b->lock);return gone;}
static void close_bulk(struct bulk *b){
 int rc=0;if(!b)return;pthread_mutex_lock(&b->lock);b->closing=1;pthread_mutex_unlock(&b->lock);
 if(b->in)rc|=b->c->a.abort_pipe(b->in);
 if(b->out)rc|=b->c->a.abort_pipe(b->out);
 {
  unsigned i;int busy;
  for(i=0;i<=160;i++){
   pthread_mutex_lock(&b->lock);busy=b->pending&&!b->completed;pthread_mutex_unlock(&b->lock);
   if(b->tx_wait.pending&&!sem_trywait(&b->tx_wait.done))b->tx_wait.pending=0;
   if(!busy&&!b->tx_wait.pending)break;
   pause_ms(NULL,5);
  }
  if(busy||b->tx_wait.pending){puts("ncm_cleanup=retained_pending_until_process_exit");return;}
 }
 if(b->in)rc|=b->c->a.close_pipe(b->in);
 if(b->out)rc|=b->c->a.close_pipe(b->out);
 if(b->device)rc|=b->c->a.detach(b->device);if(b->connection)rc|=b->c->a.disconnect(b->connection);
 if(!rc)bulk_wait_release(&b->tx_wait);
 /* Async callback storage remains live until this worker process exits. */
 printf("ncm_owned_pipes_closed result=%d callback_storage=retained_until_process_exit\n",rc);
}
static int same_network(const struct mmi_ncm_interface *a,const struct mmi_ncm_interface *b){
 return a->configuration==b->configuration && a->control==b->control && a->data==b->data &&
        a->alternate==b->alternate && a->data_protocol==b->data_protocol &&
        a->in_endpoint==b->in_endpoint && a->out_endpoint==b->out_endpoint &&
        a->in_packet==b->in_packet && a->out_packet==b->out_packet && a->mac_string==b->mac_string;
}
/* CDC class requests target the selected control interface. */
static int ncm_set(struct ep0 *e,unsigned req,unsigned iface,unsigned value,unsigned length){
 _uint32 state=0,n=0;
 int rc=e->c->a.setup(e->urb,length?URB_DIR_OUT:URB_DIR_NONE,req,0x21,value,iface,
                      length?e->buffer:NULL,length);
 if(!rc)rc=e->c->a.io(e->urb,e->pipe,NULL,NULL,1000);
 if(!rc)rc=e->c->a.status(e->urb,&state,&n);
 printf("ncm_class_set request=0x%02x interface=%u rc=%d status=0x%08lx actual=%lu\n",
        req,iface,rc,(unsigned long)state,(unsigned long)n);
 return rc || state!=USBD_STATUS_CMP || n!=length ? -1:0;
}
static int ncm_negotiate(struct ep0 *e,const struct mmi_ncm_interface *net,struct ncm_parameters *ntb){
 unsigned n=0,i;
 if(control(e,0x80,0x21,0,net->control,28,&n,NULL) || ncm_parse_parameters(ntb,e->buffer,n)){
  printf("ncm_class_failure=get_ntb_parameters interface=%u bytes=%u\n",net->control,n);return -1;
 }
 /* Limit one negotiated NTB to a single 4 KiB DMA window. */
 if(ntb->rx_max>4096)ntb->rx_max=4096;
 printf("ncm_parameters formats=%u rx_max=%lu tx_max=%lu divisor=%u remainder=%u alignment=%u caps=%u\n",
        ntb->formats,(unsigned long)ntb->rx_max,(unsigned long)ntb->tx_max,
        ntb->divisor,ntb->remainder,ntb->alignment,net->ncm_caps);
 if((ntb->formats&2) && ncm_set(e,0x84,net->control,0,0))return -1;
 if((net->ncm_caps&0x10) && ncm_set(e,0x8a,net->control,0,0))return -1;
 for(i=0;i<4;i++)e->buffer[i]=(unsigned char)(ntb->rx_max>>(i*8));
 return ncm_set(e,0x86,net->control,0,4);
}
static int select_network(struct context *c,struct mmi_phone_snapshot *p,struct ncm_parameters *ntb){
 struct usbd_connection *connection=NULL;struct usbd_device *device=NULL;usbd_device_instance_t instance;
 struct mmi_phone_snapshot current;int (*config)(struct usbd_device *,_uint8);int (*alternate)(struct usbd_device *,_uint8,_uint8);void *s;int rc=-1;
 if(reserved()||owners_absent())return -1;
 s=dlsym(c->library,"usbd_select_config");if(!s)return -1;memcpy(&config,&s,sizeof config);
 s=dlsym(c->library,"usbd_select_interface");if(!s)return -1;memcpy(&alternate,&s,sizeof alternate);
 if(connect_usb(c,&connection)||!connection)return -1;
 memset(&instance,0xff,sizeof instance);instance.path=(_uint8)p->bus;instance.devno=(_uint8)p->address;
 if(c->a.attach(connection,&instance,0,&device)||!device)goto done;
 memset(&current,0,sizeof current);
 if(instance.generation!=p->generation||phone_data(c,device,&instance,&current)||!identity(&current,p)||
    !current.network_present||!same_network(&current.network,&p->network))goto done;
 if(current.configuration!=p->network.configuration){
  c->selected_from=current.configuration;c->selected_to=p->network.configuration;
  rc=config(device,(_uint8)p->network.configuration);printf("ncm_select_configuration=%u result=%d\n",p->network.configuration,rc);if(rc)goto done;
 }
 {
  struct ep0 e;
  rc=alternate(device,(_uint8)p->network.data,0);
  if(rc){printf("ncm_idle_alternate_failed rc=%d\n",rc);goto done;}
  rc=open_ep0(c,device,&e);if(rc)goto done;
  rc=ncm_negotiate(&e,&p->network,ntb);
  if(!rc){
   rc=alternate(device,(_uint8)p->network.data,(_uint8)p->network.alternate);
   printf("ncm_select_alternate=%u interface=%u result=%d\n",p->network.alternate,p->network.data,rc);
  }
  /* Receive directed, broadcast and IPv6 multicast Ethernet traffic. */
  if(!rc && (p->network.ncm_caps&1))rc=ncm_set(&e,0x43,p->network.control,0x0e,0);
  close_ep0(&e);
 }
done:if(device)c->a.detach(device);if(connection)c->a.disconnect(connection);if(rc)return -1;
 memset(&current,0,sizeof current);
 if(take_snapshot(c,&current)||current.phones!=1||current.bus!=p->bus||!identity(&current,p)||
    !current.network_present||!same_network(&current.network,&p->network)||current.configuration!=p->network.configuration)return -1;
 *p=current;return 0;
}
static int open_bulk_pipes(struct bulk *b){
 struct context *c=b->c;struct usbd_desc_node *root=NULL;usbd_device_descriptor_t *dd;unsigned ci,ii,ei;
 dd=c->a.device(b->device,&root);if(!dd||!root||dd->idVendor!=0x05ac||dd->idProduct!=0x12a8)return -1;
 for(ci=0;ci<8;ci++){
  struct usbd_desc_node *cn=NULL;usbd_descriptors_t *cfg=c->a.parse(b->device,root,2,(int)ci,&cn);
  if(!cfg||!cn)return -1;if(cfg->configuration.bConfigurationValue!=b->wanted.network.configuration)continue;
  for(ii=0;ii<64;ii++){
   struct usbd_desc_node *in=NULL;usbd_descriptors_t *iface=c->a.parse(b->device,cn,4,(int)ii,&in);usbd_descriptors_t *rx=NULL,*tx=NULL;unsigned ins=0,outs=0;
   if(!iface)break;
   if(iface->interface.bInterfaceNumber!=b->wanted.network.data||iface->interface.bAlternateSetting!=b->wanted.network.alternate)continue;
   if(!in||iface->interface.bInterfaceClass!=10||iface->interface.bInterfaceSubClass||iface->interface.bInterfaceProtocol!=b->wanted.network.data_protocol)return -1;
   for(ei=0;ei<16;ei++){
    usbd_descriptors_t *ep=c->a.parse(b->device,in,5,(int)ei,NULL);if(!ep)break;
    if((ep->endpoint.bmAttributes&3)!=2)continue;
    if(ep->endpoint.bEndpointAddress&128){rx=ep;ins++;}else{tx=ep;outs++;}
   }
   if(ins!=1||outs!=1||!rx||!tx||rx->endpoint.bEndpointAddress!=b->wanted.network.in_endpoint||tx->endpoint.bEndpointAddress!=b->wanted.network.out_endpoint||
      ((unsigned)rx->endpoint.wMaxPacketSize&2047U)!=b->wanted.network.in_packet||((unsigned)tx->endpoint.wMaxPacketSize&2047U)!=b->wanted.network.out_packet)return -1;
   if(c->a.open_pipe(b->device,rx,&b->in)||c->a.open_pipe(b->device,tx,&b->out))return -1;
   return 0;
  }
 }
 return -1;
}
static int host_mac(struct bulk *b,unsigned char mac[6]){
 struct ep0 e;unsigned n,i;int rc=-1;
 if(open_ep0(b->c,b->device,&e))return -1;
 if(control(&e,6,0,0x300|b->wanted.network.mac_string,0x409,255,&n,NULL)||n!=26||e.buffer[0]!=26||e.buffer[1]!=3)goto done;
 memset(mac,0,6);
 for(i=0;i<12;i++){
  unsigned digit=e.buffer[2+i*2];if(e.buffer[3+i*2])goto done;
  if(digit>='0'&&digit<='9')digit-='0';else if(digit>='a'&&digit<='f')digit=digit-'a'+10;else if(digit>='A'&&digit<='F')digit=digit-'A'+10;else goto done;
  mac[i/2]=(unsigned char)((mac[i/2]<<4)|digit);
 }
 if((mac[0]&1)||!(mac[0]|mac[1]|mac[2]|mac[3]|mac[4]|mac[5]))goto done;rc=0;
done:close_ep0(&e);return rc;
}
static struct bulk *open_bulk(struct context *c,struct mmi_phone_snapshot *p,unsigned char mac[6]){
 struct bulk *b;usbd_connect_parm_t parameters;unsigned attempts;int ready=0;void *s;
 struct ncm_parameters ntb;
 if(select_network(c,p,&ntb)){puts("ncm_open_failure=select_network");return NULL;}
 b=calloc(1,sizeof *b);if(!b)return NULL;b->c=c;b->wanted=*p;b->ntb=ntb;pthread_mutex_init(&b->lock,NULL);
 s=dlsym(c->library,"usbd_setup_bulk");if(!s)return NULL;memcpy(&b->setup_bulk,&s,sizeof s);
 memset(&b->filter,0xff,sizeof b->filter);b->filter.vendor=0x05ac;b->filter.device=0x12a8;b->filter.dclass=10;b->filter.subclass=0;b->filter.protocol=(_uint8)p->network.data_protocol;
 printf("ncm_interface_filter protocol=%u data=%u alternate=%u\n",p->network.data_protocol,p->network.data,p->network.alternate);
 memset(&b->funcs,0,sizeof b->funcs);b->funcs.nentries=_USBDI_NFUNCS;b->funcs.insertion=bulk_inserted;b->funcs.removal=bulk_removed;
 memset(&parameters,0,sizeof parameters);parameters.path="/dev/io-usb/io-usb";parameters.vusb=USB_VERSION;parameters.vusbd=USBD_VERSION;parameters.ident=&b->filter;parameters.funcs=&b->funcs;parameters.connect_wait=1;
 active_bulk=b;if(c->a.connect(&parameters,&b->connection))goto fail;
 for(attempts=0;attempts<200;attempts++){pthread_mutex_lock(&b->lock);ready=b->ready&&!b->removed;pthread_mutex_unlock(&b->lock);if(ready||detached(b))break;pause_ms(c,10);}
 if(!ready){puts("ncm_open_failure=interface_callback");goto fail;}
 if(c->a.attach(b->connection,&b->instance,0,&b->device)||!b->device){puts("ncm_open_failure=attach_data");goto fail;}
 if(open_bulk_pipes(b)){puts("ncm_open_failure=bulk_endpoints");goto fail;}
 if(host_mac(b,mac)){puts("ncm_open_failure=mac_descriptor");goto fail;}
 b->rx=c->a.alloc_urb(NULL);b->tx=c->a.alloc_urb(NULL);b->rxbuf=c->a.alloc(b->ntb.rx_max);b->txbuf=c->a.alloc(4096);
 if(!b->rx||!b->tx||!b->rxbuf||!b->txbuf)goto fail;
 puts("NCM_BULK_OPEN host_mac_from_descriptor=1 no_force_claim=1");return b;
fail:close_bulk(b);return NULL;
}
static int bulk_write(struct bulk *b,const unsigned char *p,size_t n){
 _uint32 actual=0;
 int rc;
 if(detached(b)||b->tx_wait.pending||!n||n>4096){
  puts("usb_bulk path=ncm_out phase=unavailable");return -1;
 }
 memcpy(b->txbuf,p,n);
 rc=b->setup_bulk(b->tx,URB_DIR_OUT,b->txbuf,(_uint32)n);
 if(rc){printf("usb_bulk path=ncm_out phase=setup rc=%d\n",rc);return -1;}
 rc=bulk_transfer(&b->tx_wait,b->c->a.io,b->c->a.status,b->tx,b->out,1000,
                  (_uint32)n,0,"ncm_out",&actual);
 if(rc==1 && !actual)b->tx_timeouts++;
 return rc;
}
#include "rx_trace.h"
#include "ami_inventory.h"
struct live_net {unsigned char *trace_prefix;ip6_addr_t candidate;unsigned candidate_set,probes;u32_t last_probe;struct netif n;struct mmi_ncm_stream stream;struct bulk *b;unsigned rx,tx;int failed;};
u32_t sys_now(void){return (u32_t)now(NULL);}
static err_t ncm_ethernet_output(struct netif *n,struct pbuf *p){
 struct live_net *net=n->state;unsigned char frame[1600],wire[4096];size_t size;int rc;
 const struct ncm_parameters *ntb=&net->b->ntb;
 if(p->tot_len>sizeof frame)return ERR_BUF;pbuf_copy_partial(p,frame,p->tot_len,0);
 size=mmi_ntb16_encode_aligned(wire,ntb->tx_max<sizeof wire?ntb->tx_max:sizeof wire,
         frame,p->tot_len,net->stream.sequence,net->stream.packet,ntb->alignment,ntb->divisor,ntb->remainder);
 if(!size){puts("ncm_out_failure=negotiated_frame_size");net->failed=1;return ERR_BUF;}
 rc=bulk_write(net->b,wire,size);
 if(rc<0)net->failed=1;
 if(rc)return ERR_IF;
 net->stream.sequence++;
 if(!net->tx&&p->tot_len>=14)printf("ncm_first_frame direction=tx bytes=%u ethertype=%02x%02x\n",(unsigned)p->tot_len,frame[12],frame[13]);
 net->tx++;return ERR_OK;
}
static err_t ethernet_init(struct netif *n){n->name[0]='c';n->name[1]='p';n->mtu=1500;n->flags=NETIF_FLAG_ETHERNET|NETIF_FLAG_BROADCAST;n->linkoutput=ncm_ethernet_output;n->output_ip6=ethip6_output;return ERR_OK;}
static int ethernet_received(void *v,const unsigned char *p,size_t n){
 struct live_net *net=v;struct pbuf *buf=pbuf_alloc(PBUF_RAW,(u16_t)n,PBUF_POOL);if(!buf)return -1;
 if(pbuf_take(buf,p,(u16_t)n)!=ERR_OK){pbuf_free(buf);return -1;}
 if(net->n.input(buf,&net->n)!=ERR_OK){pbuf_free(buf);return -1;}
 if(!net->rx&&n>=14)printf("ncm_first_frame direction=rx bytes=%u ethertype=%02x%02x\n",(unsigned)n,p[12],p[13]);
 /* Take a hint from a complete NTB, never from a discarded fragment.
  * Confirmation still requires a usable link-local ND cache entry. */
 if(!net->candidate_set && n>=54 && !(p[6]&1) && p[12]==0x86 && p[13]==0xdd &&
    (p[14]>>4)==6 && 54u+((unsigned)p[18]<<8)+p[19]<=n &&
    p[22]==0xfe && (p[23]&0xc0)==0x80){
  memcpy(net->candidate.addr,p+22,16);
  ip6_addr_assign_zone(&net->candidate,IP6_UNICAST,&net->n);
  if(!ip6_addr_cmp_zoneless(&net->candidate,netif_ip6_addr(&net->n,0))){
   net->candidate_set=1;puts("ncm_peer_hint=link_local");
  }
 }
 net->rx++;return 0;
}
static int poll_bulk(struct bulk *b,struct live_net *net){
 unsigned count,status;int done,error,queue=0,rc;
 if(detached(b)){puts("usb_bulk path=ncm_in phase=removed");return -1;}
 pthread_mutex_lock(&b->lock);done=b->completed;count=b->received;status=b->rx_status;error=b->error;if(done){b->completed=0;b->pending=0;}
 if(!done&&!b->pending){b->pending=1;queue=1;}pthread_mutex_unlock(&b->lock);
 if(done){
  rc=bulk_completion_result(error,status,count,b->ntb.rx_max,1);
  if(rc<0 || !b->rx_reported){
   printf("usb_bulk path=ncm_in phase=completion rc=%d status=0x%08x requested=%lu actual=%u result=%d\n",error,status,(unsigned long)b->ntb.rx_max,count,rc);
   b->rx_reported=1;
  }
  if(rc<0)return -1;
  if(count&&trace_feed(&net->stream,net->trace_prefix,b->rxbuf,count)){
   printf("usb_bulk path=ncm_in phase=frame_parse actual=%u\n",count);return -1;
  }
  /* The callback has released the IN buffer. Submit again before sleeping. */
  pthread_mutex_lock(&b->lock);b->pending=1;queue=1;pthread_mutex_unlock(&b->lock);
 }
 if(queue){
  rc=b->setup_bulk(b->rx,URB_DIR_IN|URB_SHORT_XFER_OK,b->rxbuf,b->ntb.rx_max);
  if(rc){pthread_mutex_lock(&b->lock);b->pending=0;pthread_mutex_unlock(&b->lock);printf("usb_bulk path=ncm_in phase=setup rc=%d\n",rc);return -1;}
  rc=b->c->a.io(b->rx,b->in,bulk_received,b,1000);
  if(rc){pthread_mutex_lock(&b->lock);b->pending=0;pthread_mutex_unlock(&b->lock);printf("usb_bulk path=ncm_in phase=submit rc=%d\n",rc);return -1;}
 }
 return 0;
}
static int network_smoke(struct context *c,struct mmi_phone_snapshot *p){
 struct live_net *net;struct bulk *b;unsigned char mac[6];uint64_t start,t;int result=0,neighbor=0;unsigned i;
 b=open_bulk(c,p,mac);if(!b)return 30;
 net=calloc(1,sizeof *net);if(!net){close_bulk(b);return 31;}net->b=b;
 lwip_init();if(mmi_ncm_stream_init_duplex(&net->stream,p->network.in_packet,p->network.out_packet,ethernet_received,net)||!netif_add_noaddr(&net->n,net,ethernet_init,ethernet_input)){close_bulk(b);return 31;}
 net->n.hwaddr_len=6;memcpy(net->n.hwaddr,mac,6);netif_set_default(&net->n);netif_create_ip6_linklocal_address(&net->n,1);netif_set_link_up(&net->n);netif_set_up(&net->n);
 printf("NCM_IPV6_START address=%s authentication=not_started media=not_started\n",ip6addr_ntoa(netif_ip6_addr(&net->n,0)));
 start=now(c);if(!start){close_bulk(b);return 33;}while((t=now(c))>=start&&t-start<20000){
  if(poll_bulk(b,net)||net->failed){result=32;break;}sys_check_timeouts();pause_ms(c,5);
 }
 if(t<start)result=33;
 for(i=0;i<LWIP_ND6_NUM_NEIGHBORS;i++)if(neighbor_cache[i].netif==&net->n&&neighbor_cache[i].state>=ND6_REACHABLE&&neighbor_cache[i].state<=ND6_PROBE)neighbor=1;
 if(!result&&(!net->rx||!net->tx||!neighbor||!ip6_addr_isvalid(netif_ip6_addr_state(&net->n,0))))result=34;
 printf("NCM_IPV6_RESULT exit=%d received_ethernet=%u transmitted_ethernet=%u ipv6_neighbor=%d out_not_ready_timeouts=%u real_carplay=0\n",result,net->rx,net->tx,neighbor,b->tx_timeouts);
 netif_set_down(&net->n);netif_set_link_down(&net->n);netif_remove(&net->n);close_bulk(b);return result;
}
#endif

int mmi_network_diagnostic_main(int argc,char **argv){
 struct context c;struct utsname u;FILE *f;char train[96];struct mmi_phone_ops ops;struct mmi_phone_run run;struct mmi_phone_snapshot p;int rc;
 if(argc!=1&&(argc!=2||(strcmp(argv[1],"--switch-mode4")&&strcmp(argv[1],"--network"))))return 64;
#ifndef MMI_LIVE_NCM
 if(argc==2&&!strcmp(argv[1],"--network"))return 64;
#endif
 alarm(argc==2&&!strcmp(argv[1],"--network")?120:75);setvbuf(stdout,NULL,_IOLBF,0);memset(&c,0,sizeof c);
 if(uname(&u)||strcmp(u.sysname,"QNX")||strcmp(u.machine,"HB_SH7785"))return 65;
 f=fopen("/dev/shmem/sw_trainname.txt","r");if(!f)return 65;if(!fgets(train,sizeof train,f)){fclose(f);return 65;}fclose(f);train[strcspn(train,"\r\n")]=0;if(strcmp(train,"HN+_CN_AU3G_K0742"))return 65;
 if(load(&c))return 66;
 puts("MMI_PHONE_LINK_01 no_force_claim=1 no_reset=1 no_process_termination=1");
 if(argc==1){rc=take_snapshot(&c,&p);memset(p.serial,0,sizeof p.serial);printf("inspect_exit=%d real_carplay=0\n",rc);return rc?18:0;}
 memset(&ops,0,sizeof ops);ops.context=&c;ops.snapshot=take_snapshot;ops.reservation_and_no_owners=guard;ops.request_mode4=request_mode4;ops.now=now;ops.wait=pause_ms;
 rc=mmi_phone_mode4(&ops,30000,&run);
 printf("mode_flow_exit=%d requests=%u submitted=%d ambiguous_reply=%d observations=%u\n",rc,run.requests,run.mutation_submitted,run.ambiguous_reply,run.observations);
 if(rc==MMI_PHONE_NETWORK)printf("NETWORK_DESCRIPTORS_FOUND configuration=%u control=%u data=%u alt=%u in=0x%x out=0x%x mux=%u bulk_io=not_started ipv6=not_started real_carplay=0\n",run.phone.network.configuration,run.phone.network.control,run.phone.network.data,run.phone.network.alternate,run.phone.network.in_endpoint,run.phone.network.out_endpoint,run.phone.network.usbmux_interface);
 else if(run.mutation_submitted)puts("recovery=manual_phone_disconnect_reconnect_and_verify_original_state no_automatic_retry=1");
#ifdef MMI_LIVE_NCM
 if(!rc&&!strcmp(argv[1],"--network"))rc=network_smoke(&c,&run.phone);
#endif
 memset(run.phone.serial,0,sizeof run.phone.serial);puts("MMI_PHONE_LINK_COMPLETE");return rc;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Included after the QNX USB backend. The data-only entry sends a public
 * Lockdown GetValue request using the same USBMUX host as the video receiver.
 */
#include "cp_lockdown.h"

static int bound_snapshot(struct context *c,const struct mmi_phone_snapshot *anchor,
                          struct mmi_phone_snapshot *current)
{
    if(take_snapshot(c,current)){puts("bound_phone=snapshot_io_failed");return 0;}
    if(current->phones!=1){printf("bound_phone=count phones=%u\n",current->phones);return 0;}
    if(current->bus!=anchor->bus || !identity(anchor,current)){puts("bound_phone=identity_changed");return 0;}
    return 1;
}

/* The caller supplies a previously observed configuration value. Read EP0 on
 * the attached device again before selection. Re-enumeration requires a new
 * snapshot; a stale address/generation never authorizes a write. */
static int choose_config(struct context *c,const struct mmi_phone_snapshot *before,
                         unsigned target,int restoring)
{
    struct usbd_connection *connection=NULL;
    struct usbd_device *device=NULL;
    struct mmi_phone_snapshot current;
    usbd_device_instance_t instance;
    int (*select_config)(struct usbd_device *,_uint8);
    void *symbol;
    int rc=-1;
    if(!target || target>255 || !before->configuration || reserved() || owners_absent())return -1;
    symbol=dlsym(c->library,"usbd_select_config");
    if(!symbol || sizeof select_config!=sizeof symbol)return -1;
    memcpy(&select_config,&symbol,sizeof select_config);
    if(connect_usb(c,&connection) || !connection)return -1;
    memset(&instance,0xff,sizeof instance);
    instance.path=(_uint8)before->bus;instance.devno=(_uint8)before->address;
    if(c->a.attach(connection,&instance,0,&device) || !device)goto done;
    memset(&current,0,sizeof current);
    if(instance.generation!=before->generation ||
       phone_data(c,device,&instance,&current) || !identity(before,&current) ||
       current.configuration!=before->configuration ||
       (!restoring && target!=current.mux.configuration &&
        !(current.network_present && target==current.network.configuration)))goto done;
    c->selected_from=current.configuration;c->selected_to=target;
    rc=select_config(device,(_uint8)target);
done:
    if(device && c->a.detach(device))rc=-1;
    if(c->a.disconnect(connection))rc=-1;
    printf("usbmux_select from=%u to=%u restoring=%d rc=%d\n",
           before->configuration,target,restoring,rc);
    return rc;
}

static int active_mux(const struct mmi_phone_snapshot *p,struct cp_usb_info *usb)
{
    const struct mmi_mux_interface *m=&p->mux;
    if(p->phones!=1 || !p->serial_length || !m->configuration ||
       m->configuration!=p->configuration)return -1;
    memset(usb,0,sizeof *usb);
    usb->phones=usb->eligible=1;usb->bus=p->bus;usb->address=p->address;
    usb->generation=p->generation;usb->configuration=m->configuration;
    usb->interface_number=m->number;usb->in_address=m->in_endpoint;
    usb->out_address=m->out_endpoint;usb->in_packet=m->in_packet;usb->out_packet=m->out_packet;
    return 0;
}

static int query_phone_product(struct cp_phone *phone)
{
    mmi_ld_stream stream;
    mmi_ld_channel channel;
    char model[33];
    int rc;
    memset(&stream,0,sizeof stream);
    if(cp_phone_connect(phone,62078,5000,&stream))return 58;
    if(mmi_ld_init(&channel,&stream,131072)){stream.close(stream.context);return 58;}
    puts("stage=lockdown_public_getvalue key=ProductType");
    rc=cp_ld_product_type(&channel,model,5000);
    if(rc)printf("lockdown_request_error=%d\n",rc);
    else printf("LOCKDOWN_PUBLIC_REPLY key=ProductType value=%s\n",model);
    mmi_ld_close(&channel);
    return rc?59:0;
}
static int read_phone_product(const struct mmi_phone_snapshot *snapshot)
{
    struct cp_usb_info usb;
    struct cp_phone *phone;
    char error[192]="";
    int rc;
    if(active_mux(snapshot,&usb) || reserved() || owners_absent())return 45;
    printf("stage=usbmux_open configuration=%u interface=%u\n",usb.configuration,usb.interface_number);
    phone=cp_phone_open(&usb,error,sizeof error);
    if(!phone){printf("usbmux_open_failed detail=%s\n",error);return 46;}
    rc=query_phone_product(phone);
    return cp_phone_close(phone)?55:rc;
}

static int restored_config(struct context *c,const struct mmi_phone_snapshot *anchor,
                           unsigned original,unsigned selected)
{
    struct mmi_phone_snapshot current;
    if(!bound_snapshot(c,anchor,&current))return -1;
    if(current.configuration==original)return 0;
    if(current.configuration!=selected || choose_config(c,&current,original,1))return -1;
    return bound_snapshot(c,anchor,&current) && current.configuration==original ? 0 : -1;
}

static int phone_transport_result(struct context *c,const struct mmi_phone_run *flow,int mode)
{
    struct mmi_phone_snapshot current;
    unsigned selected=0,original=0,wanted;
    int net=-1,mux=-1,restore=0,rc;
    rc=mode;
    if(mode!=MMI_PHONE_NETWORK && mode!=MMI_PHONE_TIMEOUT && mode!=MMI_PHONE_LAYOUT)goto result;
    if(!bound_snapshot(c,&flow->phone,&current) || !current.configuration){rc=13;goto result;}
    original=current.configuration;
    c->selected_from=c->selected_to=0;
    wanted=current.network_present?current.network.configuration:current.mux.configuration;
    if(wanted && wanted!=original){
        choose_config(c,&current,wanted,0);
        if(c->selected_from==original)selected=c->selected_to;
        if(!bound_snapshot(c,&flow->phone,&current)){rc=13;goto cleanup;}
        if(current.configuration!=wanted){
            /* A refused composite configuration can still leave an independently
             * advertised public USBMUX configuration available on this phone. */
            unsigned fallback=current.mux.configuration;
            if(current.configuration==original && fallback && fallback!=original && fallback!=wanted){
                choose_config(c,&current,fallback,0);
                if(c->selected_from==original)selected=c->selected_to;
                if(!bound_snapshot(c,&flow->phone,&current)){rc=13;goto cleanup;}
            }
        }
    }
    mux=read_phone_product(&current);
    printf("phone_public_exit=%d\n",mux);fflush(stdout);
    if(current.network_present && current.configuration==current.network.configuration){
        net=network_smoke(c,&current);
        printf("phone_network_exit=%d\n",net);
    }else if(current.network_present){net=30;}
    rc=mode?mode:(net!=0?(net<0?30:net):mux);
cleanup:
    if(selected && selected!=original)restore=restored_config(c,&flow->phone,original,selected);
    if(restore)rc=60;
result:
    printf("PHONE_FIRST_RESULT mode_exit=%d ipv6_exit=%d lockdown_exit=%d restore_exit=%d real_phone_frames=0\n",
           mode,net,mux,restore);
    return rc;
}
static int phone_first(struct context *c,const struct mmi_phone_ops *ops)
{
    struct mmi_phone_run flow;
    int mode=mmi_phone_mode4(ops,30000,&flow);
    printf("mode_flow_exit=%d requests=%u observations=%u\n",mode,flow.requests,flow.observations);
    return phone_transport_result(c,&flow,mode);
}

/* Included after the real QNX USB/NCM backend; no synthetic modes here. */
#include "carkit_live.h"
#include "live_service.h"
#include "music.h"
#include "gf_stream.h"
#include "cp_identity.h"
#include "cp_lockdown.h"
#include "monocypher-ed25519.h"
#include <signal.h>
struct pairing_memory {unsigned char id[128],key[32];size_t length;};
static int pairing_lookup(void *v,const unsigned char *id,size_t n,unsigned char key[32]){
 struct pairing_memory *p=v;if(!p->length||p->length!=n||memcmp(p->id,id,n))return -1;memcpy(key,p->key,32);return 0;
}
static int pairing_save(void *v,const unsigned char *id,size_t n,const unsigned char key[32]){
 struct pairing_memory *p=v;if(!n||n>sizeof p->id||(p->length&&(p->length!=n||memcmp(p->id,id,n))))return -1;
 memcpy(p->id,id,n);memcpy(p->key,key,32);p->length=n;return 0;
}
static struct cp_plist *pair_read(const char *path){
 struct stat st;FILE *f;unsigned char *b;struct cp_plist *p;size_t n;
 if(lstat(path,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&077)||st.st_size<=0||st.st_size>65536)return NULL;
 f=fopen(path,"rb");if(!f)return NULL;b=malloc(65537);p=malloc(sizeof *p);
 if(!b||!p){free(b);free(p);fclose(f);return NULL;}
 n=fread(b,1,65537,f);if(ferror(f)||n>65536||cp_plist_parse(p,b,n)){free(p);p=NULL;}
 fclose(f);memset(b,0,65537);free(b);return p;
}
static volatile sig_atomic_t live_stop;
static volatile sig_atomic_t watchdog_fired;
static void live_signal(int sig){
 live_stop=1;
 if(sig==SIGALRM){
  static const char message[]="receiver_watchdog=deadline grace_s=12\n";
  if(watchdog_fired)_exit(124);
  watchdog_fired=1;alarm(12);
  (void)write(2,message,sizeof message-1);
 }
}
static void solicit_peer(struct live_net *net){
 const ip6_addr_t *src=netif_ip6_addr(&net->n,0);u32_t stamp=sys_now();
 unsigned char body[8]={128,0,0,0,0x52,8,0,0};struct pbuf *p;u16_t checksum;err_t e;
 if(!net->candidate_set||net->probes>=3||!ip6_addr_isvalid(netif_ip6_addr_state(&net->n,0))||
    (net->probes && (u32_t)(stamp-net->last_probe)<3000))return;
 p=pbuf_alloc(PBUF_IP,sizeof body,PBUF_RAM);if(!p)return;
 net->last_probe=stamp;body[7]=(unsigned char)++net->probes;
 memcpy(p->payload,body,sizeof body);
 checksum=ip6_chksum_pseudo(p,58,sizeof body,src,&net->candidate);
 memcpy((unsigned char *)p->payload+2,&checksum,2);
 e=ip6_output_if(p,src,&net->candidate,64,0,58,&net->n);pbuf_free(p);
 printf("nd6_probe=%u output=%d\n",net->probes,(int)e);
}
static int live_net_step(struct live_net *net){
 if(poll_bulk(net->b,net)||net->failed)return -1;sys_check_timeouts();solicit_peer(net);return 0;
}
#include "r8_pair.h"
static const char *begin_stage(const char *name){
 printf("stage=%s\n",name);return name;
}
static const char *item_state(const char *path,int directory){
 struct stat st;
 if(lstat(path,&st))return errno==ENOENT?"missing":"unreadable";
 return (directory?S_ISDIR(st.st_mode):S_ISREG(st.st_mode))?"present":"wrong_type";
}
struct receiver_auth {
 struct cp_soft_identity *accessory;
 struct cp_plist *pair;
 int first_pair;
 void *crypto;
 unsigned char public_key[32];
};
static int prepare_auth(char **argv,struct receiver_auth *auth,struct cp_airplay_config *airplay,const char **stage){
 int (*random_bytes)(unsigned char *,int);
 unsigned char secret[64],seed_copy[32];
 void *symbol;char error[192]="";
 /* Pin the dynamic crypto image before any provider can register finalizers.
  * It stays mapped until this single-session worker terminates. */
 auth->crypto=dlopen(argv[4],RTLD_NOW|RTLD_LOCAL);
 if(!auth->crypto){*stage=begin_stage("native_crypto");return 42;}
 *stage=begin_stage("accessory_identity");
 auth->accessory=cp_identity_open(argv[2],argv[4],error,sizeof error);
 if(!auth->accessory){printf("identity_open_failed state=%s detail=%s\n",item_state(argv[2],1),error);return 40;}
 *stage=begin_stage("phone_pair_record");
 auth->pair=pair_read(argv[3]);
 if(!auth->pair && !strcmp(argv[1],"--receiver") && getenv("MMI_R8_PAIR") &&
    !strcmp(getenv("MMI_R8_PAIR"),"1") && !strcmp(item_state(argv[3],0),"missing")){
  auth->first_pair=1;puts("pair_record=generate_in_ram consent=iphone");
 }
 if(!auth->pair&&!auth->first_pair){printf("pair_record_failed state=%s\n",item_state(argv[3],0));return 41;}
 *stage=begin_stage("native_crypto");
 symbol=dlsym(auth->crypto,"RAND_bytes");if(!symbol||sizeof random_bytes!=sizeof symbol)return 42;
 memcpy(&random_bytes,&symbol,sizeof random_bytes);
 *stage=begin_stage("native_entropy");
 if(random_bytes(airplay->seed,32)!=1)return 43;
 memcpy(seed_copy,airplay->seed,32);crypto_ed25519_key_pair(secret,auth->public_key,seed_copy);
 memset(secret,0,sizeof secret);memset(seed_copy,0,sizeof seed_copy);return 0;
}
static int open_paired_link(struct cp_phone *phone,struct cp_plist *pair,char **argv,
                            mmi_ld_stream *stream,const struct cp_wired_config *config,
                            struct mmi_carkit_live **link,const char **stage,int enroll){
 unsigned i;char error[192];uint64_t pair_started=now(NULL);
 *stage=begin_stage("phone_pair_check");
 for(i=0;i<13;i++){
  uint64_t t=now(NULL);
  int pairing_rc;
  if(live_stop||!pair_started||t<pair_started||t-pair_started>=75000u)return 57;
  /* The initial user-consent dialog can take much longer than a normal RPC.
   * Repeat only explicit pending responses, not refusal or transport error. */
  pairing_rc=cp_phone_pair_check_wait(phone,pair,enroll,i==0&&enroll?45000u:5000u);
  printf("pair_check_attempt=%u result=%d\n",i+1,pairing_rc);
  if(!pairing_rc)break;
  if(pairing_rc!=CP_LD_PENDING||live_stop){return 56;}
  pause_ms(NULL,2000);
 }
 if(i==13||live_stop){return 57;}
 *stage=begin_stage("carkit_tls");error[0]=0;
 if(cp_carkit_open(phone,pair,argv[4],argv[4],stream,error,sizeof error)){printf("carkit_open_failed detail=%s\n",error);return 47;}
 *stage=begin_stage("carkit_link");
 *link=config?mmi_carkit_live_create(stream,config):mmi_carkit_live_observer(stream);
 return *link?0:48;
}
int main(int argc,char **argv){
 struct context c;struct mmi_phone_ops ops;struct mmi_phone_run flow;struct live_net *net=NULL;struct bulk *bulk=NULL;
 struct receiver_auth auth;struct cp_phone *phone=NULL;struct cp_usb_info usb;struct mmi_phone_snapshot anchor;
 struct mmi_carkit_live *carkit=NULL;struct mmi_live_service *service=NULL;mmi_ld_stream stream;
 struct cp_wired_config wired;struct cp_airplay_config airplay;struct mmi_video_output output;
 struct pairing_memory pairing;struct utsname system;ip6_addr_t peer;char error[192]="",train[96],local[48],*end;
 unsigned char mac[6];unsigned i,count=0,original=0,selected=0;long manager;
 uint64_t start,t,frames=0,heartbeat=0;int rc=64,automatic,public_rc=-1,mux_failure=0,restore=0,display_cleanup,removed=0,first_rc;
 int auth_checked=0,local_ready=0,ipv6_ready=0,control_ready=0;
 int platform_only=argc==2&&!strcmp(argv[1],"--check-platform");
 int auth_rc=0,link_rc=0;const char *auth_stage="startup",*link_stage="usbmux_open";
 const char *stage="startup",*first_stage;FILE *f;
 memset(&stream,0,sizeof stream);memset(&airplay,0,sizeof airplay);memset(&pairing,0,sizeof pairing);
 memset(&auth,0,sizeof auth);memset(&c,0,sizeof c);memset(&flow,0,sizeof flow);memset(&usb,0,sizeof usb);
 setvbuf(stdout,NULL,_IOLBF,0);
 automatic=argc==6&&!strcmp(argv[1],"--receiver");
 if(!platform_only&&!(argc==2&&(!strcmp(argv[1],"--phone-first")||!strcmp(argv[1],"--speaker-check")||!strcmp(argv[1],"--panel-sample"))) && !automatic &&
    !(argc==6&&(!strcmp(argv[1],"--run")||!strcmp(argv[1],"--pair-and-run")))){
  puts("usage: mmi-carplay-live --panel-sample | --phone-first | --receiver|--run|--pair-and-run IDENTITY_DIR PRIVATE_PAIR_PLIST CRYPTO_LIBRARY LAYER_MANAGER_PID");return 64;
 }
 if(uname(&system)||strcmp(system.sysname,"QNX")||strcmp(system.machine,"HB_SH7785"))return 65;
 f=fopen("/dev/shmem/sw_trainname.txt","r");if(!f)return 65;
 if(!fgets(train,sizeof train,f)){fclose(f);return 65;}fclose(f);train[strcspn(train,"\r\n")]=0;if(strcmp(train,"HN+_CN_AU3G_K0742"))return 65;
 if(platform_only){
  puts("R11_PLATFORM revision=r11 build=clean1 target=K0742 arch=SH7785 receiver_started=0");
  return 0;
 }
 if(argc==2 && !strcmp(argv[1],"--speaker-check"))return mmi_speaker_check();
 if(argc==2 && !strcmp(argv[1],"--panel-sample"))return mmi_panel_sample();
 memset(&ops,0,sizeof ops);ops.context=&c;ops.snapshot=take_snapshot;ops.reservation_and_no_owners=guard;ops.request_mode4=request_mode4;ops.now=now;ops.wait=pause_ms;
 if(argc==2){alarm(140);if(load(&c))return 66;puts("stage=phone_first");return phone_first(&c,&ops);}
 manager=strtol(argv[5],&end,10);if(end==argv[5]||*end||manager>0x7fffffffL||(manager<2&&!(automatic&&manager==0)))return 64;
 if(automatic){
  puts("receiver_revision=r11 entry=direct build=clean1");
  ami_inventory();
  printf("provisioning_files accessory_identity=%s phone_pair_record=%s\n",item_state(argv[2],1),item_state(argv[3],0));
 }else{
  rc=prepare_auth(argv,&auth,&airplay,&stage);if(rc)goto done;
 }
 signal(SIGTERM,live_signal);signal(SIGINT,live_signal);
#ifdef __QNXNTO__
 signal(SIGALRM,live_signal);
#endif
 alarm(automatic?185:150);
 stage=begin_stage("usb_driver");if(load(&c)){rc=66;goto done;}
 stage=begin_stage("usb_mode");rc=mmi_phone_mode4(&ops,30000,&flow);
 printf("mode_flow_exit=%d requests=%u\n",rc,flow.requests);
 if(rc){
  if(automatic)printf("usb_mode_stop=%d secondary_mux=skipped requests=%u\n",rc,flow.requests);
  else if(rc==MMI_PHONE_TIMEOUT||rc==MMI_PHONE_LAYOUT)rc=phone_transport_result(&c,&flow,rc);
  goto done;
 }
 memset(&wired,0,sizeof wired);wired.name="MMI3G Development";wired.model="Native Receiver";wired.manufacturer="Local Development";wired.serial="K0742-DEVELOPMENT";wired.firmware="1.1";wired.hardware="SH7785";
 anchor=flow.phone;original=anchor.configuration;
 if(automatic){
  unsigned wanted=anchor.network.configuration;
  stage=begin_stage("usb_configuration");
  if(!original&&wanted){
   unsigned observation;
   struct mmi_phone_snapshot settled;
   puts("usb_configuration=waiting_for_nonzero");
   for(observation=0;observation<10&&!live_stop;observation++){
    pause_ms(NULL,500);memset(&settled,0,sizeof settled);
    if(take_snapshot(&c,&settled)||!settled.phones)continue;
    if(settled.phones!=1||settled.bus!=anchor.bus||!identity(&anchor,&settled)){rc=13;goto done;}
    if(settled.configuration&&settled.network_present&&same_network(&anchor.network,&settled.network)){
     anchor=settled;flow.phone=settled;original=settled.configuration;break;
    }
   }
   printf("usb_configuration_settle configuration=%u\n",original);
  }
  if(!original||!wanted||live_stop){rc=45;goto done;}
  if(original!=wanted){
   choose_config(&c,&anchor,wanted,0);
   if(c.selected_from==original)selected=c.selected_to;
   if(!bound_snapshot(&c,&anchor,&flow.phone)){rc=13;goto done;}
   if(flow.phone.configuration!=wanted){
    /* The mode has already been requested. A public query on an independently
     * advertised mux can still explain a refused composite configuration. */
    if(flow.phone.configuration==original && flow.phone.mux.configuration &&
       flow.phone.mux.configuration!=wanted){
     unsigned fallback=flow.phone.mux.configuration;
     if(fallback!=original){
      choose_config(&c,&flow.phone,fallback,0);
      if(c.selected_from==original)selected=c.selected_to;
      if(!bound_snapshot(&c,&anchor,&flow.phone)){rc=13;goto done;}
     }
     if(flow.phone.configuration==fallback){
      public_rc=read_phone_product(&flow.phone);printf("phone_public_exit=%d\n",public_rc);
     }
    }
    rc=30;goto done;
   }
  }
  puts("phone_public_query=not_requested");
  auth_checked=1;
  auth_rc=prepare_auth(argv,&auth,&airplay,&auth_stage);
  local_ready=auth.accessory!=NULL;
  printf("r11_local_identity=%s identity_is_not_peer_acceptance=1\n",
         local_ready?"opened":(auth_rc==40?"unavailable":"not_checked"));
  if(auth_rc)printf("iap2_local_blocker stage=%s exit=%d\n",auth_stage,auth_rc);
  if(auth_rc==40)auth.pair=pair_read(argv[3]);
  if((auth.pair||auth.first_pair)&&(!auth_rc||auth_rc==40)){
   stage=begin_stage("usbmux_open");
   if(active_mux(&flow.phone,&usb)||reserved()||owners_absent())mux_failure=45;
   else{
    phone=cp_phone_open(&usb,error,sizeof error);
    if(!phone){printf("usbmux_open_failed detail=%s\n",error);mux_failure=46;}
   }
  }
  if(phone&&auth.first_pair&&!auth_rc){
   int retry=0;
   char buid[37]={0};
   auth_stage=begin_stage("phone_pair_generate");
   puts("pair_public_key_attempt=1");
   auth.pair=r9_pair_new(phone,auth.crypto,buid,&retry);
   /* Retry ONLY the public query, never Pair, refusal or a changed phone. */
   if(!auth.pair&&retry&&!live_stop){
    struct mmi_phone_snapshot fresh;struct cp_usb_info next;
    int close_rc=cp_phone_close(phone);
    if(!close_rc){
     phone=NULL;pause_ms(NULL,250);
     if(cp_usb_reopen_safe()&&bound_snapshot(&c,&anchor,&fresh)&&
        fresh.configuration==usb.configuration&&!active_mux(&fresh,&next)&&
        next.bus==usb.bus&&next.address==usb.address&&next.generation==usb.generation&&
        next.interface_number==usb.interface_number&&next.in_address==usb.in_address&&
        next.out_address==usb.out_address&&!reserved()&&!owners_absent()){
      error[0]=0;phone=cp_phone_open(&next,error,sizeof error);
      if(phone){
       puts("pair_public_key_attempt=2 fresh_mux=1");
       auth.pair=r9_pair_new(phone,auth.crypto,buid,&retry);
      }else printf("pair_reopen_failed=%s\n",error);
     }else puts("pair_reopen_skipped=retired_or_device_changed");
    }
   }
   if(!auth.pair){auth_rc=44;puts("iap2_local_blocker stage=phone_pair_generate exit=44");}
   else puts("pair_record=ram_ready");
  }
  if(!auth.pair)puts("iap2_path=unavailable reason=phone_pair_record");
  else if(auth_rc && auth_rc!=40)puts("iap2_path=unavailable reason=local_crypto");
  else if(!phone)puts("iap2_path=unavailable reason=usbmux");
  else{
   wired.usb_interface=flow.phone.network.control;
   printf("iap2_usb_transport control=%u mux=%u data=%u\n",wired.usb_interface,usb.interface_number,flow.phone.network.data);
   
   if(auth.accessory)wired.identity=cp_identity_provider(auth.accessory);
   link_rc=open_paired_link(phone,auth.pair,argv,&stream,auth_rc?NULL:&wired,&carkit,&link_stage,auth.first_pair);
   if(!link_rc){
    printf("iap2_path=paired_carkit mode=%s\n",auth_rc?"observe_only":"receiver");
    t=start=now(NULL);link_stage=begin_stage("iap2_early");
    while(!live_stop && start && (t=now(NULL))>=start && t-start<4000){
     if(mmi_carkit_live_step(carkit)){link_rc=49;break;}
     if(!auth_rc && cp_wired_state(mmi_carkit_live_wired(carkit))==CP_W_AVAILABLE)break;
     pause_ms(NULL,5);
    }
    if(!start || !t || t<start)link_rc=17;
   }
   if(link_rc)printf("iap2_path_failure stage=%s exit=%d\n",link_stage,link_rc);
  }
 }
 stage=begin_stage("ncm_open");bulk=open_bulk(&c,&flow.phone,mac);
 if(c.selected_from==original)selected=c.selected_to;
 if(!bulk){rc=30;goto done;}
 if(phone&&(usb.bus!=flow.phone.bus||usb.address!=flow.phone.address||usb.generation!=flow.phone.generation)){
  stage=begin_stage("phone_reenumerated");rc=13;goto done;
 }
 stage=begin_stage("ipv6_interface");net=calloc(1,sizeof *net);if(!net){rc=31;goto done;}net->b=bulk;lwip_init();
 if(mmi_ncm_stream_init_duplex(&net->stream,flow.phone.network.in_packet,flow.phone.network.out_packet,ethernet_received,net)||!netif_add_noaddr(&net->n,net,ethernet_init,ethernet_input)){rc=31;goto done;}
 if(poll_bulk(bulk,net)){stage=begin_stage("ncm_receive_start");rc=32;goto done;}
 puts("ncm_receive_queued=1");
 net->n.hwaddr_len=6;memcpy(net->n.hwaddr,mac,6);netif_set_default(&net->n);netif_create_ip6_linklocal_address(&net->n,1);netif_set_link_up(&net->n);netif_set_up(&net->n);
 stage=begin_stage("ipv6_neighbor");start=now(NULL);rc=34;
 while(!live_stop&&start&&(t=now(NULL))>=start&&t-start<20000){
  if(carkit && !link_rc && mmi_carkit_live_step(carkit)){
   link_rc=49;link_stage="iap2_during_ipv6";printf("iap2_path_failure stage=%s exit=%d\n",link_stage,link_rc);
  }
  if(live_net_step(net)){rc=32;break;}count=0;
  for(i=0;i<LWIP_ND6_NUM_NEIGHBORS;i++)if(neighbor_cache[i].netif==&net->n&&neighbor_cache[i].state>=ND6_REACHABLE&&neighbor_cache[i].state<=ND6_PROBE&&ip6_addr_islinklocal(&neighbor_cache[i].next_hop_address)){peer=neighbor_cache[i].next_hop_address;count++;}
  if(count==1&&net->rx&&net->tx&&ip6_addr_isvalid(netif_ip6_addr_state(&net->n,0))){rc=0;break;}pause_ms(NULL,5);
 }
 printf("NCM_IPV6_RESULT exit=%d received_ethernet=%u transmitted_ethernet=%u ipv6_neighbor=%u out_not_ready_timeouts=%u real_carplay=0\n",
        rc,net->rx,net->tx,count==1,bulk->tx_timeouts);
 if(rc)goto done;
 ipv6_ready=1;
 net->probes=3;
 if(mux_failure){stage=begin_stage("usbmux_open");rc=mux_failure;goto done;}
 if(link_rc){rc=link_rc;stage=link_stage;goto done;}
 if(auth_rc){rc=auth_rc;stage=auth_stage;goto done;}
 if(!phone){
  stage=begin_stage("usbmux_open");
  if(active_mux(&flow.phone,&usb)||usb.configuration!=flow.phone.network.configuration||usb.interface_number!=flow.phone.network.usbmux_interface){rc=45;goto done;}
  phone=cp_phone_open(&usb,error,sizeof error);if(!phone){printf("usbmux_open_failed detail=%s\n",error);rc=46;goto done;}
 }
 if(!automatic){
  wired.usb_interface=flow.phone.network.control;
   printf("iap2_usb_transport control=%u mux=%u data=%u\n",wired.usb_interface,usb.interface_number,flow.phone.network.data);
   wired.identity=cp_identity_provider(auth.accessory);
  rc=open_paired_link(phone,auth.pair,argv,&stream,&wired,&carkit,&stage,!strcmp(argv[1],"--pair-and-run"));
  if(rc)goto done;
 }
 airplay.identifier=(const unsigned char *)"MMI3G-K0742-EXPERIMENT";airplay.identifier_length=strlen((const char *)airplay.identifier);airplay.identity=wired.identity;airplay.crypto_library=argv[4];
 airplay.store.context=&pairing;airplay.store.lookup=pairing_lookup;airplay.store.save=pairing_save;
 start=now(NULL);stage=begin_stage("iap2_authentication");
 for(;;){
  t=now(NULL);
  if(!t||t<start){rc=17;break;}
  if(live_stop){stage=begin_stage("stopped");rc=frames?0:53;break;}
  if((!automatic||!frames)&&t-start>=60000){rc=54;break;}
  if(live_net_step(net)){
   if(automatic&&frames&&detached(bulk)){puts("receiver_end=phone_disconnected");rc=0;}
   else{stage=begin_stage("ipv6_transport");rc=32;}break;
  }
  if(mmi_carkit_live_step(carkit)){
   if(automatic&&frames&&detached(bulk)){puts("receiver_end=phone_disconnected");rc=0;}
   else if(service){stage=begin_stage("carkit_connection");rc=49;}
   else rc=49;
   break;
  }
  if(!service){
   enum cp_wired_state state=cp_wired_state(mmi_carkit_live_wired(carkit));
   if(state==CP_W_AVAILABLE||state==CP_W_STARTED){
    control_ready=1;
    puts("stage=iap2_authenticated");
    stage=begin_stage("display_prepare");if(mmi_gf_stream_output(manager,&output,automatic)){rc=44;break;}
    stage=begin_stage("control_listener");
    service=mmi_live_service_create(&net->n,&peer,mmi_carkit_live_wired(carkit),&airplay,&output,t);
    if(!service){rc=50;break;}ip6addr_ntoa_r(netif_ip6_addr(&net->n,0),local,sizeof local);
    if(cp_wired_endpoint(mmi_carkit_live_wired(carkit),local,mmi_live_service_port(service),auth.public_key,"366.0")){rc=51;break;}
    printf("stage=control_listener port=%u\n",mmi_live_service_port(service));
    stage=begin_stage("video_session");
   }
  }
  if(service){
   int result=mmi_live_service_step(service,t);uint64_t previous=frames;
   frames=mmi_live_service_frames(service);
   if(!previous&&frames){stage=begin_stage("streaming");puts("receiver_first_frame=1");}
   if(automatic&&frames&&(!heartbeat||t-heartbeat>=5000)){alarm(30);heartbeat=t;}
   if(result<0){rc=52;break;}
   if(result>0||mmi_gf_stream_expired()){rc=frames?0:53;break;}
  }
  pause_ms(NULL,1);
 }
done:
#ifdef __QNXNTO__
 if(!watchdog_fired)alarm(15);
 else if(!rc)rc=124;
#endif
 first_rc=mux_failure?mux_failure:rc;first_stage=mux_failure?"usbmux_open":stage;
 if(mux_failure&&rc!=mux_failure)printf("receiver_additional_failure stage=%s exit=%d\n",stage,rc);
 rc=first_rc;
 if(service)frames=mmi_live_service_frames(service);
 mmi_live_service_destroy(service);mmi_carkit_live_destroy(carkit);
 if(stream.close)stream.close(stream.context);
 if(phone&&cp_phone_close(phone)){rc=55;if(!first_rc){first_rc=55;first_stage="usbmux_cleanup";}}
 if(net&&net->n.state==net){netif_set_down(&net->n);netif_set_link_down(&net->n);netif_remove(&net->n);}
 if(bulk)removed=detached(bulk);close_bulk(bulk);
 if(automatic&&selected&&selected!=original){
  if(removed)puts("usb_restore=phone_disconnected");
  else{restore=restored_config(&c,&anchor,original,selected);
       if(restore){rc=60;if(!first_rc){first_rc=60;first_stage="usb_restore";}}}
 }
 display_cleanup=mmi_gf_stream_cleanup_result();
 if(display_cleanup){rc=61;if(!first_rc){first_rc=61;first_stage="display_restore";}}
 if(auth.pair){memset(auth.pair,0,sizeof *auth.pair);free(auth.pair);}cp_identity_close(auth.accessory);
 memset(&pairing,0,sizeof pairing);memset(&airplay,0,sizeof airplay);
#ifdef __QNXNTO__
 alarm(0);
#endif
 if(automatic){
  if(first_rc)printf("RECEIVER_FIRST_BLOCKER stage=%s exit=%d\n",first_stage,first_rc);
  printf("RECEIVER_RESULT primary_exit=%d public_exit=%d usb_restore_exit=%d phone_removed=%d\n",first_rc,public_rc,restore,removed);
 }
 printf("session_exit=%d decoded_phone_frames=%lu display_cleanup=%d real_carplay=user_visual_confirmation_required\n",rc,(unsigned long)frames,display_cleanup);
 if(automatic){
  const char *id_state=local_ready?"opened":(auth_checked&&auth_rc==40?"unavailable":"not_checked");
  printf("R11_SUMMARY build=clean1 local_identity=%s ipv6_ready=%d control_ready=%d decoded_frames=%lu blocker=%s primary=%d exit=%d usb_restore=%d display_cleanup=%d\n",
         id_state,ipv6_ready,control_ready,(unsigned long)frames,first_rc?first_stage:"none",first_rc,rc,restore,display_cleanup);
 }
#ifdef __QNXNTO__
 /* All owned hardware and streams have been explicitly closed above.
  * Avoid running vendor library atexit hooks after unloading their code. */
 alarm(0);
 printf("receiver_exit_path=explicit_process_exit code=%d\n",rc);
 fflush(stdout);fflush(stderr);_exit(rc);
#endif
 return rc;
}
