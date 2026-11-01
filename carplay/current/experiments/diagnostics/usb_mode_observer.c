/* Native shared USB descriptor probe; no configuration changes or bulk I/O. */
#define _POSIX_C_SOURCE 200112L
#define _QNX_SOURCE 1
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <dlfcn.h>
#include <sys/utsname.h>
#include <sys/usbdi.h>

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


/* Device descriptor opens EP0 per the QNX documented device/endpoint contract.
 * Shared attach was already performed; no interface ownership is requested. */
static int query_modes(struct api *a,struct usbd_device *device) {
 usbd_descriptors_t *descriptor;struct usbd_pipe *pipe=NULL;struct usbd_urb *urb=NULL;
 unsigned char *buffer=NULL;unsigned query;int rc=-1,cleanup=0;
 descriptor=a->parse(device,NULL,1,0,NULL);
 if(!descriptor||descriptor->device.bDescriptorType!=1||descriptor->device.bLength<18||
    descriptor->device.idVendor!=0x05ac||descriptor->device.idProduct!=0x12a8)return -1;
 if(a->open_pipe(device,descriptor,&pipe)||!pipe)return -1;
 urb=a->alloc_urb(NULL);buffer=a->alloc(4);if(!urb||!buffer)goto done;
 for(query=0;query<2;query++){
  _uint32 status=0,actual=0;unsigned request=query?0x45:0x08,length=query?4:1,rtype=query?0x40:0;
  int result;memset(buffer,0,4);
  if(a->setup(urb,URB_DIR_IN|URB_SHORT_XFER_OK,(_uint16)request,(_uint16)rtype,0,0,buffer,(_uint32)length))goto done;
  result=a->io(urb,pipe,NULL,NULL,1000);
  if(a->status(urb,&status,&actual)||actual>length)goto done;
  printf("ep0_query=0x%02x rtype=0x%02x result=%d status=0x%08lx actual=%lu\n",request,rtype,result,(unsigned long)status,(unsigned long)actual);
  if(result||(status&USBD_URB_STATUS_MASK)!=USBD_STATUS_CMP||(status&USBD_USB_STATUS_MASK)){
   if(!query)goto done;
   puts("apple_usb_mode=unavailable vendor_query_optional=1");continue;
  }
  if(!query){if(actual!=1)goto done;printf("get_configuration_confirmed=%u source=standard_EP0\n",(unsigned)buffer[0]);}
  else {
   unsigned i;if(actual!=3&&actual!=4){puts("apple_usb_mode=unsupported_response_length");continue;}
   printf("apple_usb_mode_bytes=");for(i=0;i<actual;i++)printf("%s%u",i?":":"",(unsigned)buffer[i]);putchar('\n');
  }
  fflush(stdout);
 }
 rc=0;
done:
 cleanup|=a->abort_pipe(pipe);cleanup|=a->close_pipe(pipe);
 /* On uncertain completion retain allocation until this bounded process exits. */
 if(!cleanup){if(urb)a->free_urb(urb);if(buffer)a->free(buffer);}
 else {puts("ep0_cleanup=deferred_to_process_exit");rc=-1;}
 return rc;
}

static int phone_descriptors(struct api *a, struct usbd_device *device,
                             struct usbd_desc_node *device_node, unsigned configs, int verbose)
{
    unsigned ci, matches = 0;
    if (!device_node || configs == 0 || configs > 8) return -1;
    for (ci = 0; ci < configs; ++ci) {
        struct usbd_desc_node *cn = NULL;
        usbd_descriptors_t *configuration;
        if (verbose) { printf("scan_config_begin=%u\n",ci);fflush(stdout); }
        configuration = a->parse(device, device_node, 2, ci, &cn);
        unsigned ii;
        if (!configuration || !cn || configuration->configuration.bDescriptorType != 2 ||
            configuration->configuration.bLength < 9) return -1;
        if (verbose) printf("configuration_index=%u value=%u interfaces=%u total_length=%u active=unknown\n",
               ci, (unsigned)configuration->configuration.bConfigurationValue,
               (unsigned)configuration->configuration.bNumInterfaces,
               (unsigned)configuration->configuration.wTotalLength);
        /* Occurrence indices include alternate settings. Bound every traversal. */
        for (ii = 0; ii < 32; ++ii) {
            struct usbd_desc_node *in = NULL;
            usbd_descriptors_t *interface = a->parse(device, cn, 4, ii, &in);
            unsigned ei, bulk_in = 0, bulk_out = 0, in_addr = 0, out_addr = 0;
            unsigned in_packet = 0, out_packet = 0;
            if (!interface) break;
            if (!in || interface->interface.bDescriptorType != 4 ||
                interface->interface.bLength < 9) return -1;
            if (verbose) printf("interface=%u alternate=%u class=%02x/%02x/%02x endpoints=%u\n",
                   (unsigned)interface->interface.bInterfaceNumber,
                   (unsigned)interface->interface.bAlternateSetting,
                   (unsigned)interface->interface.bInterfaceClass,
                   (unsigned)interface->interface.bInterfaceSubClass,
                   (unsigned)interface->interface.bInterfaceProtocol,
                   (unsigned)interface->interface.bNumEndpoints);
            for (ei = 0; ei < 16; ++ei) {
                usbd_descriptors_t *endpoint = a->parse(device, in, 5, ei, NULL);
                unsigned address, attributes, packet;
                if (!endpoint) break;
                if (endpoint->endpoint.bDescriptorType != 5 || endpoint->endpoint.bLength < 7) return -1;
                address = endpoint->endpoint.bEndpointAddress;
                attributes = endpoint->endpoint.bmAttributes & 3;
                packet = endpoint->endpoint.wMaxPacketSize & 0x7ff;
                if (verbose) printf("endpoint=0x%02x transfer_type=%u max_packet=%u\n", address, attributes, packet);
                if (attributes != 2 || (address & 15) == 0) continue;
                if (address & 0x80) { ++bulk_in; in_addr = address; in_packet = packet; }
                else { ++bulk_out; out_addr = address; out_packet = packet; }
            }
            if (ei == 16) return -1;
            if (interface->interface.bInterfaceClass == 0xff &&
                interface->interface.bInterfaceSubClass == 0xfe &&
                interface->interface.bInterfaceProtocol == 2 &&
                bulk_in == 1 && bulk_out == 1 && in_packet && out_packet) {
                ++matches;
                if (verbose) printf("usbmux_candidate_config=%u interface=%u alternate=%u in=0x%02x out=0x%02x in_packet=%u out_packet=%u\n",
                       (unsigned)configuration->configuration.bConfigurationValue,
                       (unsigned)interface->interface.bInterfaceNumber,
                       (unsigned)interface->interface.bAlternateSetting,
                       in_addr, out_addr, in_packet, out_packet);
            }
        }
        if (ii == 32) return -1;
        if (verbose) { printf("scan_config_end=%u\n",ci);fflush(stdout); }
    }
    return (int)matches;
}

/* Model the documented DEVICE -> CONFIG -> INTERFACE -> ENDPOINT hierarchy.
 * A NULL configuration root deliberately fails, catching the first revision.
 * Test data includes a synthetic control endpoint, as QNX's tree does.
 */
static int test_variant;
static unsigned char test_nodes[3];
static void *const test_device_node=&test_nodes[0];
static void *const test_config_node=&test_nodes[1];
static void *const test_interface_node=&test_nodes[2];
static usbd_descriptors_t test_config, test_interface, test_endpoint;
static usbd_descriptors_t *test_parse(struct usbd_device *device,
    struct usbd_desc_node *root, _uint8 type, int index, struct usbd_desc_node **node)
{
    (void)device;
    if (type==2 && root==test_device_node && index==0) {
        if (node) *node=test_config_node;
        return &test_config;
    }
    if (type==4 && root==test_config_node && index==0) {
        if (node) *node=test_interface_node;
        return &test_interface;
    }
    if (type==5 && root==test_interface_node &&
        (index<3 || test_variant==5)) {
        memset(&test_endpoint,0,sizeof(test_endpoint));
        test_endpoint.endpoint.bLength=7; test_endpoint.endpoint.bDescriptorType=5;
        test_endpoint.endpoint.bmAttributes=index==0 ? 0 : 2;
        test_endpoint.endpoint.bEndpointAddress=index==1 ? 0x85 : 0x04;
        if (index==0) test_endpoint.endpoint.bEndpointAddress=0;
        if (test_variant==3 && index==2) test_endpoint.endpoint.bEndpointAddress=0x86;
        test_endpoint.endpoint.wMaxPacketSize=64;
        return &test_endpoint;
    }
    return NULL;
}

static int parser_self_test(void)
{
    struct api a;
    int variant;
    const int expected[]={1,0,0,0,-1,-1};
    memset(&a,0,sizeof(a)); a.parse=test_parse;
    for (variant=0; variant<6; ++variant) {
        int result;
        test_variant=variant;
        memset(&test_config,0,sizeof(test_config));
        test_config.configuration.bLength=variant==4 ? 8 : 9;
        test_config.configuration.bDescriptorType=2;
        test_config.configuration.bConfigurationValue=3;
        memset(&test_interface,0,sizeof(test_interface));
        test_interface.interface.bLength=9; test_interface.interface.bDescriptorType=4;
        test_interface.interface.bInterfaceNumber=1;
        test_interface.interface.bInterfaceClass=0xff;
        test_interface.interface.bInterfaceSubClass=variant==1 ? 0xfd : 0xfe;
        test_interface.interface.bInterfaceProtocol=variant==2 ? 3 : 2;
        result=phone_descriptors(&a,NULL,test_device_node,1,0);
        if (result!=expected[variant]) return 1;
    }
    return phone_descriptors(&a,NULL,NULL,1,0)==-1 ? 0 : 1;
}

int main(void)
{
    struct utsname system;
    FILE *file;
    char train[96];
    void *library;
    struct api a;
    struct usbd_connection *connection = NULL;
    usbd_connect_parm_t parameters;
    unsigned bus, attached = 0, phones = 0, candidates = 0, conflicts = 0;
    int rc, result = 0;
    static char output_buffer[4096];
    setvbuf(stdout, output_buffer, _IOFBF, sizeof(output_buffer));
    alarm(12);
    puts("MMI_USB_DESCRIPTORS_0.1");
    puts("probe_output_mode=buffered_configuration_flush");
    fflush(stdout);
    if (uname(&system) || strcmp(system.sysname,"QNX") || strcmp(system.machine,"HB_SH7785")) return 64;
    file = fopen("/dev/shmem/sw_trainname.txt", "r");
    if (!file) return 65;
    if (!fgets(train,sizeof(train),file)) { fclose(file); return 66; }
    fclose(file); train[strcspn(train,"\r\n")] = 0;
    if (strcmp(train,"HN+_CN_AU3G_K0742")) return 67;
    if (parser_self_test()) { puts("parser_self_tests=failed"); return 71; }
    puts("parser_self_tests=7_passed");
    library = dlopen("/lib/libusbdi.so.2", RTLD_NOW | RTLD_LOCAL);
    if (!library) return 68;
    a.connect = (int (*)(usbd_connect_parm_t *,struct usbd_connection **))dlsym(library,"usbd_connect");
    a.disconnect = (int (*)(struct usbd_connection *))dlsym(library,"usbd_disconnect");
    a.info = (int (*)(struct usbd_connection *,_uint32,usbd_hcd_info_t *))dlsym(library,"usbd_hcd_ext_info");
    a.topology = (int (*)(struct usbd_connection *,_uint8,usbd_bus_topology_t *))dlsym(library,"usbd_topology_ext");
    a.attach = (int (*)(struct usbd_connection *,usbd_device_instance_t *,size_t,struct usbd_device **))dlsym(library,"usbd_attach");
    a.detach = (int (*)(struct usbd_device *))dlsym(library,"usbd_detach");
    a.device = (usbd_device_descriptor_t *(*)(struct usbd_device *,struct usbd_desc_node **))dlsym(library,"usbd_device_descriptor");
    a.parse = (usbd_descriptors_t *(*)(struct usbd_device *,struct usbd_desc_node *,_uint8,int,struct usbd_desc_node **))dlsym(library,"usbd_parse_descriptors");
    if (!a.connect || !a.disconnect || !a.info || !a.topology || !a.attach || !a.detach || !a.device || !a.parse) {
        dlclose(library); return 69;
    }

#define FN(member,name) do {void *sym=dlsym(library,name);if(sizeof(a.member)!=sizeof(sym)||!sym){dlclose(library);return 69;}memcpy(&a.member,&sym,sizeof(a.member));}while(0)
    FN(open_pipe,"usbd_open_pipe");FN(close_pipe,"usbd_close_pipe");FN(abort_pipe,"usbd_abort_pipe");
    FN(alloc_urb,"usbd_alloc_urb");FN(free_urb,"usbd_free_urb");FN(alloc,"usbd_alloc");FN(free,"usbd_free");
    FN(setup,"usbd_setup_vendor");FN(io,"usbd_io");FN(status,"usbd_urb_status");
#undef FN

    memset(&parameters,0,sizeof(parameters));
    parameters.path = "/dev/io-usb/io-usb";
    parameters.vusb = USB_VERSION; parameters.vusbd = USBD_VERSION; parameters.connect_wait = 1;
    rc = a.connect(&parameters,&connection);
    printf("connect_result=%d mode=shared_query\n",rc);
    if (rc || !connection) { dlclose(library); return 70; }
    for (bus=0; bus<8; ++bus) {
        usbd_hcd_info_t info;
        usbd_bus_topology_t tree;
        unsigned address;
        memset(&info,0,sizeof(info));
        if (a.info(connection,bus,&info)) continue;
        memset(&tree,0xff,sizeof(tree));
        rc = a.topology(connection,(_uint8)bus,&tree);
        if (rc) { result=2; continue; }
        for (address=1; address<64; ++address) {
            usbd_device_instance_t instance;
            struct usbd_device *device = NULL;
            struct usbd_desc_node *device_node = NULL;
            usbd_device_descriptor_t *descriptor;
            int found;
            if (tree.ports[address].upstream_devno == 0xff) continue;
            memset(&instance,0xff,sizeof(instance));
            instance.path=(_uint8)bus; instance.devno=(_uint8)address;
            rc=a.attach(connection,&instance,0,&device);
            printf("shared_attach_bus=%u address=%u result=%d instance_config=%lu iface=%lu alternate=%lu\n",
                   bus,address,rc,(unsigned long)instance.config,
                   (unsigned long)instance.iface,(unsigned long)instance.alternate);
            if (rc || !device) { ++conflicts; continue; }
            ++attached;
            descriptor=a.device(device,&device_node);
            if (!descriptor || descriptor->bLength<18 || descriptor->bDescriptorType!=1) result=2;
            else {
                printf("device_bus=%u address=%u vendor=%04x product=%04x configurations=%u raw_speed=%u\n",
                       bus,address,(unsigned)descriptor->idVendor,(unsigned)descriptor->idProduct,
                       (unsigned)descriptor->bNumConfigurations,(unsigned)tree.ports[address].upstream_port_speed);
                fflush(stdout);
                if (descriptor->idVendor==0x05ac && descriptor->idProduct==0x12a8) {
                    ++phones;
                    if(query_modes(&a,device))result=2;
                    found=phone_descriptors(&a,device,device_node,descriptor->bNumConfigurations,1);
                    if (found<0) result=2; else candidates+=(unsigned)found;
                }
            }
            rc=a.detach(device);
            printf("detach_result=%d bus=%u address=%u\n",rc,bus,address);
            if (rc) result=2;
        }
    }
    rc=a.disconnect(connection);
    printf("disconnect_result=%d shared_attached=%u attach_failures=%u phones=%u candidates=%u\n",
           rc,attached,conflicts,phones,candidates);
    if (rc) result=2;
    if (dlclose(library)) result=2;
    puts("active_configuration=see_per_phone_EP0_queries configuration_changes=0 bulk_transfers=0 carplay_session=0");
    puts("MMI_USB_MODE_OBSERVER_COMPLETE");
    fflush(stdout);
    alarm(0);
    return result;
}
