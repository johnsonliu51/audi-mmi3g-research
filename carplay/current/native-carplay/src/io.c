/* SPDX-License-Identifier: GPL-3.0-only */
#include "../include/cp_io.h"
#include <string.h>
int cp_knob_begin(struct cp_knob *k,uint32_t generation)
{ if (!k || !generation || k->active) return -1;k->generation=generation;k->buttons=0;k->active=1;return 0; }
int cp_knob_report(struct cp_knob *k,uint32_t generation,unsigned buttons,int wheel,unsigned char out[4])
{ if (!k || !out || !k->active || generation!=k->generation || (buttons&~7u) || wheel< -127 || wheel>127) return -1;out[0]=(unsigned char)buttons;out[1]=out[2]=0;out[3]=(unsigned char)wheel;k->buttons=buttons;return 0; }
int cp_knob_end(struct cp_knob *k,unsigned char out[4])
{ if (!k || !out || !k->active) return -1;memset(out,0,4);k->buttons=0;k->active=0;return 0; }
static int sample(const unsigned char *p,int be)
{ unsigned v=be?((unsigned)p[0]<<8)|p[1]:((unsigned)p[1]<<8)|p[0];return v>=32768?(int)v-65536:(int)v; }
static void put(unsigned char *p,int be,int value)
{ unsigned v=(unsigned)value&65535u;p[be?0:1]=(unsigned char)(v>>8);p[be?1:0]=(unsigned char)v; }
int cp_pcm16_convert(const unsigned char *in,size_t n,unsigned ic,int ib,unsigned char *out,size_t cap,unsigned oc,int ob,size_t *written)
{
    size_t frames,i,need;int a,b,v;uintptr_t ip=(uintptr_t)in,op=(uintptr_t)out;
    if (!written || (!in && n) || !out || (ic!=1 && ic!=2) || (oc!=1 && oc!=2) || (ib!=0 && ib!=1) || (ob!=0 && ob!=1) || n%(ic*2) || n>262144) return -1;
    frames=n/(ic*2);need=frames*oc*2;if (need>cap || (n && need && (op>=ip?op-ip<n:ip-op<need))) return -1;
    for (i=0;i<frames;++i) { a=sample(in+i*ic*2,ib);b=ic==2?sample(in+i*ic*2+2,ib):a;v=oc==1?(a+b)/2:a;put(out+i*oc*2,ob,v);if (oc==2) put(out+i*4+2,ob,b); }
    *written=need;return 0;
}
