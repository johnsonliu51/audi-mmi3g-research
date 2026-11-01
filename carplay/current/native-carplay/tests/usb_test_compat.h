/* Host semantic model only: NOT a QNX ABI substitute. */
#include <stdint.h>
#include <stddef.h>
#include <errno.h>
#ifndef ETIMEDOUT
#define ETIMEDOUT 110
#endif
typedef uint32_t _uint32;
typedef uint16_t _uint16;
typedef uint8_t _uint8;
struct usbd_connection { int exclusive; };
struct usbd_device { int placeholder; };
struct usbd_desc_node { int kind; };
struct usbd_pipe { int kind; };
struct usbd_urb { unsigned direction,length;void *buffer; };
typedef struct { unsigned path,devno,generation,config,iface,alternate; } usbd_device_instance_t;
typedef struct { unsigned vendor,device,dclass,subclass,protocol; } usbd_device_ident_t;
typedef struct { unsigned nentries;void (*insertion)(struct usbd_connection *,usbd_device_instance_t *);void (*removal)(struct usbd_connection *,usbd_device_instance_t *); } usbd_funcs_t;
typedef struct { char *path;unsigned vusb,vusbd,connect_wait;usbd_device_ident_t *ident;usbd_funcs_t *funcs; } usbd_connect_parm_t;
typedef struct { int unused; } usbd_hcd_info_t;
typedef struct { struct { _uint8 upstream_devno; } ports[64]; } usbd_bus_topology_t;
typedef struct { unsigned bLength,idVendor,idProduct; } usbd_device_descriptor_t;
typedef struct { unsigned bConfigurationValue; } usbd_configuration_descriptor_t;
typedef union {
    struct { unsigned bLength,bDescriptorType,bInterfaceClass,bInterfaceSubClass,bInterfaceProtocol,bAlternateSetting,bInterfaceNumber; } interface;
    struct { unsigned bLength,bDescriptorType,bEndpointAddress,bmAttributes;int wMaxPacketSize; } endpoint;
} usbd_descriptors_t;
#define USB_VERSION 1
#define USBD_VERSION 1
#define _USBDI_NFUNCS 3
#define URB_DIR_IN 1
#define URB_DIR_OUT 2
#define URB_SHORT_XFER_OK 4
#define USBD_URB_STATUS_MASK 255u
#define USBD_USB_STATUS_MASK 65280u
#define USBD_STATUS_TIMEOUT 3
#define USBD_STATUS_CMP 1
#define RTLD_NOW 0
#define RTLD_LOCAL 0
typedef int pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER 0
static int pthread_mutex_lock(pthread_mutex_t *p) { (void)p;return 0; }
static int pthread_mutex_unlock(pthread_mutex_t *p) { (void)p;return 0; }
struct timespec { long tv_sec,tv_nsec; };
#define CLOCK_MONOTONIC 0
static uint64_t fake_time=1000;
static int clock_gettime(int clock,struct timespec *t) { (void)clock;t->tv_sec=(long)(fake_time/1000);t->tv_nsec=(long)(fake_time%1000)*1000000;return 0; }
static int nanosleep(const struct timespec *a,struct timespec *b) { (void)b;fake_time+=(unsigned)(a->tv_nsec/1000000);return 0; }
static void *dlopen(const char *,int);
static void *dlsym(void *,const char *);
static int dlclose(void *);
