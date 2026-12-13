/* SPDX-License-Identifier: GPL-3.0-only
 * One producer and one QNX resource manager on a single-core SH.
 * Cursor stores publish complete copies. Never overwrite unread audio.
 */
#include "audio_ring.h"
#include <string.h>
#define FENCE() __asm__ __volatile__("":::"memory")
static void le32(unsigned char *p,unsigned n){p[0]=n;p[1]=n>>8;p[2]=n>>16;p[3]=n>>24;}
int audio_init(struct audio_ring *a,unsigned rate,int tone){
 unsigned i;
 if(rate!=44100&&rate!=48000)return -1;
 memset(a,0,sizeof(*a));a->rate=rate;
 a->length=tone?rate*6:0x70000000u;
 memcpy(a->header,"RIFF\0\0\0\0WAVEfmt \020\0\0\0\001\0\002\0",24);
 le32(a->header+4,a->length+36);le32(a->header+24,rate);le32(a->header+28,rate*4);
 memcpy(a->header+32,"\004\0\020\0data",8);le32(a->header+40,a->length);
 if(tone){
  /* Two separated tones at -25 dBFS peak; no changes to system volume. */
  for(i=0;i<a->length/4;i++){
   unsigned t=i%(rate*3/4),period=i<rate*3/4?96:64;
   int phase=(int)(t%period),q=(int)period/4,v,gain;
   if(t>=rate/2)continue;
   gain=t<480?(int)t:(t+480>rate/2?(int)(rate/2-t):480);
   v=(phase<2*q?phase-q:3*q-phase)*1800*gain/(480*q);
   a->bytes[i*4]=a->bytes[i*4+2]=(unsigned char)v;
   a->bytes[i*4+1]=a->bytes[i*4+3]=(unsigned char)((unsigned short)v>>8);
  }
  a->produced=a->length;
 }
 return 0;
}
int audio_append(struct audio_ring *a,const void *data,size_t n){
 unsigned start=a->produced,at=start%AUDIO_CAP,part=AUDIO_CAP-at;
 if(!data||!n||n%4||n>AUDIO_CAP||n>a->length-start)return -1;
 if(start-a->consumed>AUDIO_CAP-n)return 0;
 if(part>n)part=n;
 memcpy(a->bytes+at,data,part);
 if(n>part)memcpy(a->bytes,(const unsigned char *)data+part,n-part);
 FENCE();a->produced=start+n;return (int)n;
}
/* -2 waits for the producer. A far seek for metadata must never advance
 * the consumer cursor or keep the audio service blocked. */
int audio_read(struct audio_ring *a,unsigned pos,void *out,unsigned n){
 unsigned off,end,at,part,done=0;
 unsigned char *dst=out;
 if(!n||pos>=a->length+AUDIO_HEAD)return 0;
 if(pos<AUDIO_HEAD){
  done=AUDIO_HEAD-pos;if(done>n)done=n;
  memcpy(dst,a->header+pos,done);
  pos+=done;dst+=done;n-=done;
  if(!n)return (int)done;
 }
 off=pos-AUDIO_HEAD;end=a->produced;FENCE();
 if(n>a->length-off)n=a->length-off;
 if(off>=end){
  if(done)return (int)done;
  if(off-end>AUDIO_CAP){memset(dst,0,n);return (int)n;}
  return -2;
 }
 if(end-off>AUDIO_CAP)return -1;
 if(n>end-off)n=end-off;
 at=off%AUDIO_CAP;part=AUDIO_CAP-at;if(part>n)part=n;
 memcpy(dst,a->bytes+at,part);if(n>part)memcpy(dst+part,a->bytes,n-part);
 FENCE();
 if(a->produced-off>AUDIO_CAP)return -1;
 if(off<=a->consumed&&off+n>a->consumed)a->consumed=off+n;
 return (int)(done+n);
}
