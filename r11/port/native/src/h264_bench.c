/* SPDX-License-Identifier: GPL-3.0-only. Decode-only experiment, never a renderer. */
#define _POSIX_C_SOURCE 200112L
#include "../include/cp_h264.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <sys/utsname.h>
#endif
struct output { FILE *yuv;unsigned frames,width,height; };
#ifndef _WIN32
static void timed_out(int signal_number) { (void)signal_number;_exit(124); }
#endif
static size_t next_start(const unsigned char *data,size_t size,size_t offset)
{
    size_t i;for (i=offset;i+3<=size;++i) if (!data[i] && !data[i+1] && (data[i+2]==1 || (i+4<=size && !data[i+2] && data[i+3]==1))) return i;return size;
}
static uint64_t clock_ns(void)
{
#ifdef _WIN32
    LARGE_INTEGER ticks,frequency;QueryPerformanceCounter(&ticks);QueryPerformanceFrequency(&frequency);return (uint64_t)(ticks.QuadPart/frequency.QuadPart)*1000000000+(uint64_t)(ticks.QuadPart%frequency.QuadPart)*1000000000/(uint64_t)frequency.QuadPart;
#else
    struct timespec t;if (clock_gettime(CLOCK_MONOTONIC,&t)) return 0;return (uint64_t)t.tv_sec*1000000000+(unsigned)t.tv_nsec;
#endif
}
static int picture(void *context,const struct cp_h264_picture *p)
{
    struct output *out=context;unsigned plane,row,width,height,left,top;const unsigned char *base=p->i420;size_t offset=0;
    ++out->frames;out->width=p->visible_width;out->height=p->visible_height;
    if (!out->yuv) return 0;
    for (plane=0;plane<3;++plane) {
        unsigned stride=plane?p->width/2:p->width;
        width=plane?p->visible_width/2:p->visible_width;height=plane?p->visible_height/2:p->visible_height;left=plane?p->left/2:p->left;top=plane?p->top/2:p->top;
        for (row=0;row<height;++row) if (fwrite(base+offset+(row+top)*stride+left,1,width,out->yuv)!=width) return -1;
        offset+=plane?p->width*p->height/4:p->width*p->height;
    }return 0;
}
int main(int argc,char **argv)
{
    struct output output;struct cp_h264 *decoder;FILE *file;unsigned char *input;long bytes;int rc=2;uint64_t start,end;double fps;size_t pos,next;
    setvbuf(stdout,NULL,_IONBF,0);memset(&output,0,sizeof(output));
    if (argc<2 || argc>3) { puts("mmi-h264-bench ANNEXB_FILE [PC_ONLY_YUV_OUTPUT]");return 64; }
#ifndef _WIN32
    { struct utsname platform;FILE *train;char s[96];if (uname(&platform) || strcmp(platform.sysname,"QNX") || strcmp(platform.machine,"HB_SH7785")) return 65;train=fopen("/dev/shmem/sw_trainname.txt","r");if (!train) return 65;if (!fgets(s,sizeof(s),train)) { fclose(train);return 65; }fclose(train);s[strcspn(s,"\r\n")]=0;if (strcmp(s,"HN+_CN_AU3G_K0742")) return 65; }
    if (argc!=2) return 64;signal(SIGALRM,timed_out);alarm(45);
#else
    if (argc==3) { output.yuv=fopen(argv[2],"wb");if (!output.yuv) return 2; }
#endif
    file=fopen(argv[1],"rb");if (!file) return 2;
    if (fseek(file,0,SEEK_END) || (bytes=ftell(file))<1 || bytes>2097152 || fseek(file,0,SEEK_SET)) { fclose(file);return 2; }
    input=malloc((size_t)bytes);if (!input) { fclose(file);return 2; }
    if (fread(input,1,(size_t)bytes,file)!=(size_t)bytes) { free(input);fclose(file);return 2; }fclose(file);
    decoder=cp_h264_create(picture,&output);if (!decoder) { free(input);return 2; }
    puts("MMI_H264_SOFTWARE_BENCH_0.1 baseline_only=1 display_changed=0 audio_changed=0 persistent_writes=0");
    start=clock_ns();
    pos=next_start(input,(size_t)bytes,0);
    if (start && !pos) {
        rc=0;
        while (pos<(size_t)bytes) { next=next_start(input,(size_t)bytes,pos+4);if (cp_h264_feed(decoder,input+pos,next-pos)) { rc=2;break; }pos=next; }
        if (!rc && cp_h264_flush(decoder)) rc=2;
    }
    end=clock_ns();fps=end>start?(double)output.frames*1000000000.0/(double)(end-start):0;
    printf("decode_result=%s frames=%u width=%u height=%u elapsed_ms=%.3f fps=%.3f output_file_io_in_timing=%u\n",rc?"failed":"complete",output.frames,output.width,output.height,(double)(end-start)/1000000.0,fps,output.yuv?1u:0u);
    cp_h264_destroy(decoder);free(input);if (output.yuv && fclose(output.yuv)) rc=2;
    printf("decoder_heap_peak=%lu decoder_heap_after_shutdown=%lu\n",(unsigned long)cp_h264_memory_peak(),(unsigned long)cp_h264_memory_current());if (cp_h264_memory_current()) rc=2;
    puts("MMI_H264_SOFTWARE_BENCH_COMPLETE");return rc;
}
