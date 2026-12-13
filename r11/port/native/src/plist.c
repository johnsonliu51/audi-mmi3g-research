/* SPDX-License-Identifier: GPL-3.0-only. XML/bplist00 subset for Lockdown/AirPlay.
 * No external entities, network, indefinite allocation or unbounded recursion. */
#include "../include/cp_plist.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

void cp_plist_init(struct cp_plist *p) { if (p) memset(p,0,sizeof(*p)); }
static int utf8(const unsigned char *s,size_t n)
{
    size_t i=0;unsigned c,k,minimum;
    while (i<n) {
        c=s[i++];if (c<128) { if (!c || (c<32 && c!=9 && c!=10 && c!=13)) return -1;continue; }
        if (c>=0xc2 && c<=0xdf) { k=1;c&=31;minimum=128; }
        else if (c>=0xe0 && c<=0xef) { k=2;c&=15;minimum=2048; }
        else if (c>=0xf0 && c<=0xf4) { k=3;c&=7;minimum=65536; } else return -1;
        if (k>n-i) return -1;
        while (k--) { if ((s[i]&192)!=128) return -1;c=(c<<6)|(s[i++]&63); }
        if (c<minimum || c>0x10ffff || (c>=0xd800 && c<=0xdfff)) return -1;
    }return 0;
}
int cp_plist_add(struct cp_plist *p,int parent,enum cp_plist_kind kind,const void *data,size_t length,uint64_t integer)
{
    struct cp_plist_node *n;int id,last;
    if (!p || p->count>=CP_PLIST_NODES || kind<CP_P_DICT || kind>CP_P_SINT || (!data && length) || length>CP_PLIST_BYTES-p->used) return -1;
    if (parent<0) { if (p->count) return -1; }
    else if ((unsigned)parent>=p->count || (p->nodes[parent].kind!=CP_P_DICT && p->nodes[parent].kind!=CP_P_ARRAY)) return -1;
    if (kind!=CP_P_STRING && kind!=CP_P_DATA && length) return -1;
    if (kind==CP_P_STRING && utf8(data,length)) return -1;
    id=(int)p->count++;n=&p->nodes[id];memset(n,0,sizeof(*n));n->kind=kind;n->child=n->next=-1;n->offset=p->used;n->length=length;n->integer=integer;
    if (length) { memcpy(p->bytes+p->used,data,length);p->used+=length; }
    if (parent>=0) {
        last=p->nodes[parent].child;
        if (last<0) p->nodes[parent].child=id;
        else { while (p->nodes[last].next>=0) last=p->nodes[last].next;p->nodes[last].next=id; }
    }return id;
}
int cp_plist_key(struct cp_plist *p,int dict,const char *key)
{ if (!key || dict<0 || (unsigned)dict>=p->count || p->nodes[dict].kind!=CP_P_DICT) return -1;return cp_plist_add(p,dict,CP_P_STRING,key,strlen(key),0); }
const unsigned char *cp_plist_bytes(const struct cp_plist *p,int id,size_t *length)
{
    const struct cp_plist_node *n;
    if (!p || !length || id<0 || (unsigned)id>=p->count) return NULL;n=&p->nodes[id];
    if ((n->kind!=CP_P_STRING && n->kind!=CP_P_DATA) || n->offset>p->used || n->length>p->used-n->offset) return NULL;
    *length=n->length;return p->bytes+n->offset;
}
int cp_plist_find(const struct cp_plist *p,int dict,const char *key)
{
    int i,value;size_t length,n;
    if (!p || !key || dict<0 || (unsigned)dict>=p->count || p->nodes[dict].kind!=CP_P_DICT) return -1;
    n=strlen(key);i=p->nodes[dict].child;
    while (i>=0) {
        const unsigned char *bytes=cp_plist_bytes(p,i,&length);value=p->nodes[i].next;
        if (!bytes || p->nodes[i].kind!=CP_P_STRING || value<0) return -1;
        if (n==length && !memcmp(key,bytes,n)) return value;i=p->nodes[value].next;
    }return -1;
}
struct xml { const unsigned char *s;size_t size,pos;struct cp_plist *p; };
static void space(struct xml *x) { while (x->pos<x->size && (x->s[x->pos]==' ' || x->s[x->pos]=='\r' || x->s[x->pos]=='\n' || x->s[x->pos]=='\t')) ++x->pos; }
static int take(struct xml *x,const char *s)
{ size_t n=strlen(s);if (n>x->size-x->pos || memcmp(x->s+x->pos,s,n)) return 0;x->pos+=n;return 1; }
static int put_code(unsigned char *out,size_t *size,unsigned value)
{
    unsigned char b[4];size_t n;
    if (!value || value>0x10ffff || (value>=0xd800 && value<=0xdfff) || (value<32 && value!=9 && value!=10 && value!=13)) return -1;
    if (value<128) { b[0]=(unsigned char)value;n=1; }
    else if (value<2048) { b[0]=(unsigned char)(192|(value>>6));b[1]=(unsigned char)(128|(value&63));n=2; }
    else if (value<65536) { b[0]=(unsigned char)(224|(value>>12));b[1]=(unsigned char)(128|((value>>6)&63));b[2]=(unsigned char)(128|(value&63));n=3; }
    else { b[0]=(unsigned char)(240|(value>>18));b[1]=(unsigned char)(128|((value>>12)&63));b[2]=(unsigned char)(128|((value>>6)&63));b[3]=(unsigned char)(128|(value&63));n=4; }
    if (n>CP_PLIST_BYTES-*size) return -1;memcpy(out+*size,b,n);*size+=n;return 0;
}
static int text(struct xml *x,const char *end,unsigned char *out,size_t *size)
{
    *size=0;
    while (x->pos<x->size) {
        unsigned value=0,base=10,digits=0;
        if (take(x,end)) return utf8(out,*size);
        if (x->s[x->pos]=='<') return -1;
        if (x->s[x->pos]!='&') { if (*size==CP_PLIST_BYTES) return -1;out[(*size)++]=x->s[x->pos++];continue; }
        ++x->pos;
        if (take(x,"amp;")) value='&';else if (take(x,"lt;")) value='<';else if (take(x,"gt;")) value='>';
        else if (take(x,"quot;")) value='"';else if (take(x,"apos;")) value='\'';
        else if (take(x,"#")) {
            if (take(x,"x")) base=16;
            while (x->pos<x->size && x->s[x->pos]!=';') {
                unsigned d=x->s[x->pos++];if (d>='0' && d<='9') d-='0';else if (base==16 && d>='a' && d<='f') d=d-'a'+10;else if (base==16 && d>='A' && d<='F') d=d-'A'+10;else return -1;
                if (++digits>8 || value>(0x10ffff-d)/base) return -1;value=value*base+d;
            }
            if (!digits || !take(x,";")) return -1;
        } else return -1;
        if (put_code(out,size,value)) return -1;
    }return -1;
}
static int b64value(unsigned c)
{ if (c>='A' && c<='Z') return c-'A';if (c>='a' && c<='z') return c-'a'+26;if (c>='0' && c<='9') return c-'0'+52;if (c=='+') return 62;if (c=='/') return 63;return -1; }
static int base64_decode(unsigned char *s,size_t *n)
{
    size_t i,used=0;unsigned q[4],k=0,done=0;int v;
    for (i=0;i<*n;++i) {
        if (s[i]==' ' || s[i]=='\t' || s[i]=='\r' || s[i]=='\n') continue;
        if (done) return -1;v=s[i]=='='?64:b64value(s[i]);if (v<0) return -1;q[k++]=(unsigned)v;
        if (k==4) {
            if (q[0]>63 || q[1]>63 || (q[2]==64 && q[3]!=64)) return -1;
            s[used++]=(unsigned char)((q[0]<<2)|(q[1]>>4));
            if (q[2]!=64) { s[used++]=(unsigned char)((q[1]<<4)|(q[2]>>2));if (q[3]!=64) s[used++]=(unsigned char)((q[2]<<6)|q[3]);else if (q[2]&3) return -1; }
            else if (q[1]&15) return -1;
            done=q[3]==64;k=0;
        }
    }if (k) return -1;*n=used;return 0;
}
static int xml_value(struct xml *x,int parent,unsigned depth,int key,unsigned char *scratch)
{
    int id,child,negative;size_t n;uint64_t value=0;unsigned i;
    if (depth>16) return -1;space(x);
    if (key) {
        if (take(x,"<key/>")) return cp_plist_add(x->p,parent,CP_P_STRING,NULL,0,0);
        if (!take(x,"<key>") || text(x,"</key>",scratch,&n)) return -1;
        return cp_plist_add(x->p,parent,CP_P_STRING,scratch,n,0);
    }
    if (take(x,"<dict/>") || take(x,"<dict />")) return cp_plist_add(x->p,parent,CP_P_DICT,NULL,0,0);
    if (take(x,"<array/>") || take(x,"<array />")) return cp_plist_add(x->p,parent,CP_P_ARRAY,NULL,0,0);
    if (take(x,"<dict>")) {
        id=cp_plist_add(x->p,parent,CP_P_DICT,NULL,0,0);if (id<0) return -1;
        for (;;) { space(x);if (take(x,"</dict>")) return id;child=xml_value(x,id,depth+1,1,scratch);if (child<0 || xml_value(x,id,depth+1,0,scratch)<0) return -1; }
    }
    if (take(x,"<array>")) {
        id=cp_plist_add(x->p,parent,CP_P_ARRAY,NULL,0,0);if (id<0) return -1;
        for (;;) { space(x);if (take(x,"</array>")) return id;if (xml_value(x,id,depth+1,0,scratch)<0) return -1; }
    }
    if (take(x,"<string/>") || take(x,"<string />")) return cp_plist_add(x->p,parent,CP_P_STRING,NULL,0,0);
    if (take(x,"<string>")) { if (text(x,"</string>",scratch,&n)) return -1;return cp_plist_add(x->p,parent,CP_P_STRING,scratch,n,0); }
    if (take(x,"<data/>") || take(x,"<data />")) return cp_plist_add(x->p,parent,CP_P_DATA,NULL,0,0);
    if (take(x,"<data>")) { if (text(x,"</data>",scratch,&n) || base64_decode(scratch,&n)) return -1;return cp_plist_add(x->p,parent,CP_P_DATA,scratch,n,0); }
    if (take(x,"<true/>") || take(x,"<true />")) return cp_plist_add(x->p,parent,CP_P_BOOL,NULL,0,1);
    if (take(x,"<false/>") || take(x,"<false />")) return cp_plist_add(x->p,parent,CP_P_BOOL,NULL,0,0);
    if (take(x,"<integer>")) {
        if (text(x,"</integer>",scratch,&n) || !n || n>20) return -1;negative=scratch[0]=='-';
        if (negative && n==1) return -1;
        for (i=negative?1u:0u;i<n;++i) { unsigned d=scratch[i]-'0';if (d>9 || value>(UINT64_MAX-d)/10) return -1;value=value*10+d; }
        if (negative && value>(UINT64_C(1)<<63)) return -1;
        return cp_plist_add(x->p,parent,negative?CP_P_SINT:CP_P_UINT,NULL,0,negative?0-value:value);
    }
    return -1;
}
static uint64_t be(const unsigned char *p,unsigned n)
{ uint64_t v=0;while (n--) v=(v<<8)|*p++;return v; }
struct binary { const unsigned char *s;size_t size,table;unsigned offsets,refs;uint64_t objects;struct cp_plist *p;unsigned char active[CP_PLIST_NODES]; };
static int binary_length(struct binary *b,size_t *pos,unsigned low,size_t *length)
{
    uint64_t n=low;unsigned width;
    if (low==15) {
        if (*pos>=b->table || (b->s[*pos]>>4)!=1 || (b->s[*pos]&15)>3) return -1;
        width=1u<<(b->s[(*pos)++]&15);if (width>b->table-*pos) return -1;n=be(b->s+*pos,width);*pos+=width;
    }
    if (n>CP_PLIST_BYTES) return -1;*length=(size_t)n;return 0;
}
static int binary_value(struct binary *b,uint64_t object,int parent,unsigned depth,unsigned char *scratch)
{
    uint64_t raw;size_t pos,n,i,used=0;unsigned type,low,width,c;int id,result=-1;
    if (depth>16 || object>=b->objects || b->active[object]) return -1;
    b->active[object]=1;raw=be(b->s+b->table+(size_t)object*b->offsets,b->offsets);
    if (raw<8 || raw>=b->table) goto done;pos=(size_t)raw;type=b->s[pos]>>4;low=b->s[pos++]&15;
    if (type==0 && (low==8 || low==9)) { result=cp_plist_add(b->p,parent,CP_P_BOOL,NULL,0,low==9);goto done; }
    if (type==1) {
        if (low>4) goto done;width=1u<<low;if (width>b->table-pos) goto done;
        if (width==16) { if (be(b->s+pos,8)) goto done;pos+=8;width=8; }
        else if (width==8 && (b->s[pos]&128)) { result=cp_plist_add(b->p,parent,CP_P_SINT,NULL,0,be(b->s+pos,width));goto done; }
        result=cp_plist_add(b->p,parent,CP_P_UINT,NULL,0,be(b->s+pos,width));goto done;
    }
    if (type==2) {
        if (low!=2 && low!=3) goto done;width=1u<<low;if (width>b->table-pos) goto done;
        raw=be(b->s+pos,width);id=cp_plist_add(b->p,parent,CP_P_REAL,NULL,0,0);if (id<0) goto done;
        if (width==4) { uint32_t bits=(uint32_t)raw;float f;memcpy(&f,&bits,4);b->p->nodes[id].real=f; }
        else memcpy(&b->p->nodes[id].real,&raw,8);result=id;goto done;
    }
    if (type!=4 && type!=5 && type!=6 && type!=10 && type!=13) goto done;
    if (binary_length(b,&pos,low,&n)) goto done;
    if (type==10 || type==13) {
        size_t refs=n*(type==13?2:1);if (refs>(b->table-pos)/b->refs) goto done;
        id=cp_plist_add(b->p,parent,type==13?CP_P_DICT:CP_P_ARRAY,NULL,0,0);if (id<0) goto done;
        for (i=0;i<n;++i) {
            if (type==13) { int key=binary_value(b,be(b->s+pos+i*b->refs,b->refs),id,depth+1,scratch);if (key<0 || b->p->nodes[key].kind!=CP_P_STRING) goto done; }
            if (binary_value(b,be(b->s+pos+(i+(type==13?n:0))*b->refs,b->refs),id,depth+1,scratch)<0) goto done;
        }result=id;goto done;
    }
    if (n>(b->table-pos)/(type==6?2:1)) goto done;
    if (type==6) {
        for (i=0;i<n;++i) {
            c=(unsigned)be(b->s+pos+2*i,2);
            if (c>=0xd800 && c<=0xdbff) { unsigned next;if (++i>=n) goto done;next=(unsigned)be(b->s+pos+2*i,2);if (next<0xdc00 || next>0xdfff) goto done;c=0x10000+((c-0xd800)<<10)+(next-0xdc00); }
            if (put_code(scratch,&used,c)) goto done;
        }
        result=cp_plist_add(b->p,parent,CP_P_STRING,scratch,used,0);
    } else result=cp_plist_add(b->p,parent,type==4?CP_P_DATA:CP_P_STRING,b->s+pos,n,0);
done:
    b->active[object]=0;return result;
}
static int validate(const struct cp_plist *p,int id,unsigned depth,unsigned char *seen)
{
    const struct cp_plist_node *n;int i,j,v;unsigned count=0;
    if (id<0 || (unsigned)id>=p->count || depth>16 || seen[id]) return -1;
    seen[id]=1;n=&p->nodes[id];
    if (n->kind<CP_P_DICT || n->kind>CP_P_SINT || n->offset>p->used || n->length>p->used-n->offset) return -1;
    if (n->kind==CP_P_STRING && utf8(p->bytes+n->offset,n->length)) return -1;
    if (n->kind!=CP_P_ARRAY && n->kind!=CP_P_DICT) return n->child<0?0:-1;
    for (i=n->child;i>=0;i=p->nodes[i].next) {
        if (validate(p,i,depth+1,seen)) return -1;++count;
        if (n->kind==CP_P_DICT && (count&1)) {
            if (p->nodes[i].kind!=CP_P_STRING || p->nodes[i].next<0) return -1;
            for (j=n->child;j!=i;) { v=p->nodes[j].next;if (p->nodes[j].length==p->nodes[i].length && !memcmp(p->bytes+p->nodes[j].offset,p->bytes+p->nodes[i].offset,p->nodes[i].length)) return -1;j=p->nodes[v].next; }
        }
    }
    return n->kind==CP_P_DICT && (count&1)?-1:0;
}
static int valid_tree(const struct cp_plist *p)
{ unsigned char seen[CP_PLIST_NODES];unsigned i;if (!p || !p->count || p->count>CP_PLIST_NODES || p->used>CP_PLIST_BYTES || p->nodes[0].next!=-1) return -1;memset(seen,0,sizeof(seen));if (validate(p,0,0,seen)) return -1;for (i=0;i<p->count;++i) if (!seen[i]) return -1;return 0; }
int cp_plist_parse(struct cp_plist *p,const unsigned char *s,size_t size)
{
    unsigned char *scratch;int result=-1;
    if (!p || !s || size<1 || size>131072) return -1;
    cp_plist_init(p);
    /* Scratch is heap allocated: recursion shares it, keeping stack bounded. */
    scratch=(unsigned char *)0;
    {
        scratch=malloc(CP_PLIST_BYTES);if (!scratch) return -1;
        if (size>=40 && !memcmp(s,"bplist00",8)) {
            struct binary b;const unsigned char *t=s+size-32;uint64_t table,top,objects;size_t i;
            memset(&b,0,sizeof(b));b.s=s;b.size=size;b.p=p;b.offsets=t[6];b.refs=t[7];objects=be(t+8,8);top=be(t+16,8);table=be(t+24,8);
            for (i=0;i<6;++i) if (t[i]) goto finish;
            if (!b.offsets || b.offsets>8 || !b.refs || b.refs>8 || !objects || objects>CP_PLIST_NODES || top>=objects || table<8 || table>size-32 || objects>(size-32-(size_t)table)/b.offsets || table+objects*b.offsets!=size-32) goto finish;
            b.objects=objects;b.table=(size_t)table;result=binary_value(&b,top,-1,0,scratch)<0?-1:0;
        } else {
            struct xml x;x.s=s;x.size=size;x.pos=0;x.p=p;space(&x);
            if (take(&x,"<?xml version=\"1.0\" encoding=\"UTF-8\"?>") || take(&x,"<?xml version=\"1.0\"?>")) space(&x);
            if (take(&x,"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">")) space(&x);
            if (!take(&x,"<plist version=\"1.0\">")) goto finish;
            if (xml_value(&x,-1,0,0,scratch)<0) goto finish;space(&x);
            if (!take(&x,"</plist>")) goto finish;space(&x);result=x.pos==size?0:-1;
        }
finish:
        free(scratch);
    }
    if (result || valid_tree(p)) { cp_plist_init(p);return -1; }return 0;
}
struct output { unsigned char *data;size_t capacity,used;int failed; };
static void emit(struct output *o,const void *p,size_t n)
{ if (n>(size_t)-1-o->used) { o->failed=1;return; }if (o->data) { if (n>o->capacity-o->used) { o->failed=1;return; }memcpy(o->data+o->used,p,n); }o->used+=n; }
static void literal(struct output *o,const char *s) { emit(o,s,strlen(s)); }
static void xml_node(const struct cp_plist *p,int id,struct output *o,int key)
{
    const struct cp_plist_node *n=&p->nodes[id];int i;size_t k;char number[32];unsigned index=0;
    static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    switch (n->kind) {
    case CP_P_DICT:case CP_P_ARRAY:
        literal(o,n->kind==CP_P_DICT?"<dict>":"<array>");
        for (i=n->child;i>=0;i=p->nodes[i].next) xml_node(p,i,o,n->kind==CP_P_DICT && !(index++&1));
        literal(o,n->kind==CP_P_DICT?"</dict>":"</array>");break;
    case CP_P_STRING:
        literal(o,key?"<key>":"<string>");
        for (k=0;k<n->length;++k) { unsigned char c=p->bytes[n->offset+k];if (c=='&') literal(o,"&amp;");else if (c=='<') literal(o,"&lt;");else if (c=='>') literal(o,"&gt;");else emit(o,&c,1); }
        literal(o,key?"</key>":"</string>");break;
    case CP_P_DATA:
        literal(o,"<data>");for (k=0;k<n->length;k+=3) {
            const unsigned char *s=p->bytes+n->offset+k;size_t left=n->length-k;char q[4];
            q[0]=alphabet[s[0]>>2];q[1]=alphabet[((s[0]&3)<<4)|(left>1?s[1]>>4:0)];q[2]=left>1?alphabet[((s[1]&15)<<2)|(left>2?s[2]>>6:0)]:'=';q[3]=left>2?alphabet[s[2]&63]:'=';emit(o,q,4);
        }literal(o,"</data>");break;
    case CP_P_BOOL:literal(o,n->integer?"<true/>":"<false/>");break;
    case CP_P_UINT:case CP_P_SINT:
        { uint64_t v=n->kind==CP_P_SINT && (n->integer>>63)?0-n->integer:n->integer;size_t pos=sizeof(number);do { number[--pos]=(char)('0'+v%10);v/=10; } while (v);literal(o,"<integer>");if (n->kind==CP_P_SINT && (n->integer>>63)) literal(o,"-");emit(o,number+pos,sizeof(number)-pos);literal(o,"</integer>"); }break;
    default:o->failed=1;break; /* Binary real values supported; XML real not needed by Lockdown. */
    }
}
static void xml_document(const struct cp_plist *p,struct output *o)
{ literal(o,"<?xml version=\"1.0\" encoding=\"UTF-8\"?><plist version=\"1.0\">");xml_node(p,0,o,0);literal(o,"</plist>"); }
int cp_plist_xml(const struct cp_plist *p,unsigned char *out,size_t capacity,size_t *written)
{
    struct output o;if (!written || valid_tree(p)) return -1;memset(&o,0,sizeof(o));xml_document(p,&o);if (o.failed) return -1;*written=o.used;
    if (!out) return 0;if (capacity<o.used) return -2;o.data=out;o.capacity=capacity;o.used=0;xml_document(p,&o);return o.failed?-1:0;
}
static void emit_be(struct output *o,uint64_t n,unsigned width)
{ unsigned char b[8];unsigned i;for (i=0;i<width;++i) { b[width-i-1]=(unsigned char)n;n>>=8; }emit(o,b,width); }
static void binary_prefix(struct output *o,unsigned type,size_t n)
{ unsigned char tag=(unsigned char)((type<<4)|(n<15?n:15));emit(o,&tag,1);if (n>=15) { unsigned char integer=0x12;emit(o,&integer,1);emit_be(o,n,4); } }
static int binary_document(const struct cp_plist *p,struct output *o)
{
    size_t offsets[CP_PLIST_NODES],table,n;unsigned id,pass;int i;unsigned char tag,tail[6]={0};
    literal(o,"bplist00");
    for (id=0;id<p->count;++id) {
        const struct cp_plist_node *v=&p->nodes[id];offsets[id]=o->used;
        switch (v->kind) {
        case CP_P_DICT:case CP_P_ARRAY:
            n=0;for (i=v->child;i>=0;i=p->nodes[i].next) ++n;
            binary_prefix(o,v->kind==CP_P_DICT?13:10,v->kind==CP_P_DICT?n/2:n);
            for (pass=0;pass<(v->kind==CP_P_DICT?2u:1u);++pass) { unsigned j=0;for (i=v->child;i>=0;i=p->nodes[i].next,++j) if (v->kind!=CP_P_DICT || j%2==pass) emit_be(o,(unsigned)i,1); }break;
        case CP_P_DATA:binary_prefix(o,4,v->length);emit(o,p->bytes+v->offset,v->length);break;
        case CP_P_STRING:
            /* UTF-8 bytes are encoded as UTF-16BE, including surrogate pairs. */
            n=0;for (i=0;(size_t)i<v->length;++i) { unsigned c=p->bytes[v->offset+i];if ((c&192)!=128) n+=c>=240?2:1; }
            binary_prefix(o,6,n);
            { size_t k=0;while (k<v->length) { unsigned c=p->bytes[v->offset+k++],count=0;if (c>=240) { c&=7;count=3; }else if (c>=224) { c&=15;count=2; }else if (c>=192) { c&=31;count=1; }while (count--) c=(c<<6)|(p->bytes[v->offset+k++]&63);if (c>=65536) { c-=65536;emit_be(o,0xd800+(c>>10),2);emit_be(o,0xdc00+(c&1023),2); }else emit_be(o,c,2); } }break;
        case CP_P_UINT:tag=v->integer>INT64_MAX?0x14:0x13;emit(o,&tag,1);if (tag==0x14) emit_be(o,0,8);emit_be(o,v->integer,8);break;
        case CP_P_SINT:tag=0x13;emit(o,&tag,1);emit_be(o,v->integer,8);break;
        case CP_P_BOOL:tag=v->integer?9:8;emit(o,&tag,1);break;
        case CP_P_REAL:{ uint64_t bits;tag=0x23;emit(o,&tag,1);memcpy(&bits,&v->real,8);emit_be(o,bits,8); }break;
        default:return -1;
        }
    }
    table=o->used;for (id=0;id<p->count;++id) emit_be(o,offsets[id],4);
    emit(o,tail,6);tag=4;emit(o,&tag,1);tag=1;emit(o,&tag,1);emit_be(o,p->count,8);emit_be(o,0,8);emit_be(o,table,8);return o->failed?-1:0;
}
int cp_plist_binary(const struct cp_plist *p,unsigned char *out,size_t capacity,size_t *written)
{
    struct output o;if (!written || valid_tree(p)) return -1;memset(&o,0,sizeof(o));if (binary_document(p,&o)) return -1;*written=o.used;
    if (!out) return 0;if (capacity<o.used) return -2;o.data=out;o.capacity=capacity;o.used=0;return binary_document(p,&o);
}
static int copy_node(struct cp_plist *out,int parent,const struct cp_plist *p,int id,unsigned depth)
{
    int added,child;const struct cp_plist_node *n;if (id<0 || (unsigned)id>=p->count || depth>16) return -1;n=&p->nodes[id];
    added=cp_plist_add(out,parent,n->kind,p->bytes+n->offset,n->length,n->integer);if (added<0) return -1;out->nodes[added].real=n->real;
    for (child=n->child;child>=0;child=p->nodes[child].next) if (copy_node(out,added,p,child,depth+1)<0) return -1;return added;
}
int cp_plist_copy(struct cp_plist *out,int parent,const struct cp_plist *p,int id)
{ if (!out || out==p || valid_tree(p)) return -1;return copy_node(out,parent,p,id,0); }
int cp_plist_put(struct cp_plist *p,int dict,const char *key,enum cp_plist_kind kind,const void *data,size_t length,uint64_t integer)
{ if (cp_plist_key(p,dict,key)<0) return -1;return cp_plist_add(p,dict,kind,data,length,integer); }
