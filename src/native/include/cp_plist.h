/* SPDX-License-Identifier: GPL-3.0-only. Bounded property-list tree. */
#ifndef CP_PLIST_H
#define CP_PLIST_H
#include <stddef.h>
#include <stdint.h>
#define CP_PLIST_NODES 256
#define CP_PLIST_BYTES 65536
enum cp_plist_kind { CP_P_DICT=1,CP_P_ARRAY,CP_P_STRING,CP_P_DATA,CP_P_UINT,CP_P_BOOL,CP_P_REAL,CP_P_SINT };
struct cp_plist_node { enum cp_plist_kind kind;int child,next;size_t offset,length;uint64_t integer;double real; };
/* Around 78 KiB: allocate on heap, never on a small QNX thread stack. */
struct cp_plist { struct cp_plist_node nodes[CP_PLIST_NODES];unsigned count;size_t used;unsigned char bytes[CP_PLIST_BYTES]; };
void cp_plist_init(struct cp_plist *);
int cp_plist_add(struct cp_plist *,int parent,enum cp_plist_kind,const void *,size_t,uint64_t);
int cp_plist_key(struct cp_plist *,int dict,const char *key);
int cp_plist_find(const struct cp_plist *,int dict,const char *key);
const unsigned char *cp_plist_bytes(const struct cp_plist *,int,size_t *);
int cp_plist_parse(struct cp_plist *,const unsigned char *,size_t);
int cp_plist_xml(const struct cp_plist *,unsigned char *,size_t,size_t *);
int cp_plist_binary(const struct cp_plist *,unsigned char *,size_t,size_t *);
int cp_plist_copy(struct cp_plist *,int parent,const struct cp_plist *,int node);
int cp_plist_put(struct cp_plist *,int dict,const char *key,enum cp_plist_kind,const void *,size_t,uint64_t);
#endif
