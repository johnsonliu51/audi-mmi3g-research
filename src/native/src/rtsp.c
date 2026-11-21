/* SPDX-License-Identifier: GPL-3.0-only. Strict bounded RTSP/HTTP request framing. */
#include "../include/cp_rtsp.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define HEADER_LIMIT 16384u
#define BODY_LIMIT 131072u
struct cp_rtsp { cp_rtsp_request_callback callback;void *context;unsigned char header[HEADER_LIMIT],*body;size_t header_used,body_used;int parsed,failed,ended;struct cp_rtsp_request request; };
static int equal(const char *a,const char *b)
{ unsigned x,y;while (*a && *b) { x=(unsigned char)*a++;y=(unsigned char)*b++;if (x>='A' && x<='Z') x+=32;if (y>='A' && y<='Z') y+=32;if (x!=y) return 0; }return !*a && !*b; }
static int decimal(const char *s,uint32_t *value)
{ uint32_t v=0;unsigned d,count=0;if (!*s) return -1;while (*s) { d=(unsigned char)*s++-'0';if (d>9 || ++count>10 || v>(UINT32_MAX-d)/10) return -1;v=v*10+d; }*value=v;return 0; }
static int copy(char *out,size_t capacity,const char *value)
{ size_t n=strlen(value);if (!n || n>=capacity) return -1;memcpy(out,value,n+1);return 0; }
static int parse(struct cp_rtsp *p)
{
    char *line=(char *)p->header,*end,*colon,*value,*space,*protocol;uint32_t body=0;unsigned seen_length=0,seen_type=0,count=0;
    memset(&p->request,0,sizeof(p->request));p->header[p->header_used-2]=0;
    end=strstr(line,"\r\n");if (!end) return -1;*end=0;
    if (strchr(line,'\r') || strchr(line,'\n') || strchr(line,'\t')) return -1;
    space=strchr(line,' ');if (!space) return -1;*space++=0;protocol=strchr(space,' ');if (!protocol) return -1;*protocol++=0;
    if (strchr(protocol,' ') || (strcmp(protocol,"RTSP/1.0") && strcmp(protocol,"HTTP/1.1")) || copy(p->request.method,sizeof(p->request.method),line) || copy(p->request.path,sizeof(p->request.path),space) || copy(p->request.protocol,sizeof(p->request.protocol),protocol)) return -1;
    for (value=line;*value;++value) if ((*value<'A' || *value>'Z') && *value!='_') return -1;
    line=end+2;
    while (*line) {
        if (++count>64 || *line==' ' || *line=='\t') return -1;end=strstr(line,"\r\n");if (!end) return -1;*end=0;
        if (strchr(line,'\r') || strchr(line,'\n')) return -1;
        colon=strchr(line,':');if (!colon || colon==line) return -1;*colon=0;value=colon+1;while (*value==' ' || *value=='\t') ++value;
        for (space=line;*space;++space) if (!((*space>='a' && *space<='z') || (*space>='A' && *space<='Z') || (*space>='0' && *space<='9') || *space=='-')) return -1;
        space=value+strlen(value);while (space>value && (space[-1]==' ' || space[-1]=='\t')) *--space=0;
        if (equal(line,"content-length")) { if (seen_length++ || decimal(value,&body) || body>BODY_LIMIT) return -1; }
        else if (equal(line,"cseq")) { if (p->request.has_cseq || decimal(value,&p->request.cseq)) return -1;p->request.has_cseq=1; }
        else if (equal(line,"content-type")) { if (seen_type++ || copy(p->request.content_type,sizeof(p->request.content_type),value)) return -1; }
        else if (equal(line,"transfer-encoding")) return -1;
        line=end+2;
    }
    p->request.length=body;p->request.body=p->body;return 0;
}
struct cp_rtsp *cp_rtsp_create(cp_rtsp_request_callback callback,void *context)
{ struct cp_rtsp *p;if (!callback) return NULL;p=calloc(1,sizeof(*p));if (!p) return NULL;p->callback=callback;p->context=context;p->body=malloc(BODY_LIMIT);if (!p->body) { free(p);return NULL; }return p; }
void cp_rtsp_destroy(struct cp_rtsp *p)
{ if (p) { memset(p->body,0,BODY_LIMIT);free(p->body);memset(p,0,sizeof(*p));free(p); } }
int cp_rtsp_feed(struct cp_rtsp *p,const unsigned char *data,size_t length)
{
    size_t n;unsigned char c;
    if (!p || (!data && length) || p->failed || p->ended) return -1;
    while (length) {
        if (!p->parsed) {
            c=*data++;--length;if (!c || (c<32 && c!='\r' && c!='\n' && c!='\t') || c>=127 || p->header_used==HEADER_LIMIT) goto failed;
            p->header[p->header_used++]=c;
            if (p->header_used<4 || memcmp(p->header+p->header_used-4,"\r\n\r\n",4)) continue;
            if (parse(p)) goto failed;p->parsed=1;
        }
        n=p->request.length-p->body_used;if (n>length) n=length;
        if (n) memcpy(p->body+p->body_used,data,n);p->body_used+=n;data+=n;length-=n;
        if (p->body_used==p->request.length) {
            if (p->callback(p->context,&p->request)) goto failed;p->parsed=0;p->header_used=p->body_used=0;
        }
    }return 0;
failed:p->failed=1;return -1;
}
int cp_rtsp_eof(struct cp_rtsp *p)
{ if (!p || p->failed || p->ended) return -1;p->ended=1;return p->header_used || p->body_used?-1:0; }
int cp_rtsp_response(const struct cp_rtsp_request *request,unsigned status,const char *type,const unsigned char *body,size_t length,unsigned char *out,size_t capacity,size_t *written)
{
    char header[512],sequence[48],content[160];int n;const char *reason;
    if (!request || !out || !written || (!body && length) || length>BODY_LIMIT || (strcmp(request->protocol,"RTSP/1.0") && strcmp(request->protocol,"HTTP/1.1"))) return -1;
    reason=status==200?"OK":status==400?"Bad Request":status==404?"Not Found":status==501?"Not Implemented":status==500?"Internal Server Error":NULL;if (!reason) return -1;
    sequence[0]=content[0]=0;
    if (request->has_cseq) snprintf(sequence,sizeof(sequence),"CSeq: %lu\r\n",(unsigned long)request->cseq);
    if (type) { if (strlen(type)>127 || strchr(type,'\r') || strchr(type,'\n')) return -1;snprintf(content,sizeof(content),"Content-Type: %s\r\n",type); }
    n=snprintf(header,sizeof(header),"%s %u %s\r\n%s%sContent-Length: %lu\r\n\r\n",request->protocol,status,reason,sequence,content,(unsigned long)length);
    if (n<0 || (size_t)n>=sizeof(header)) return -1;*written=(size_t)n+length;if (*written>capacity) return -2;
    memcpy(out,header,(size_t)n);if (length) memcpy(out+n,body,length);return 0;
}
