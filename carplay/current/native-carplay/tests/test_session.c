/* SPDX-License-Identifier: GPL-3.0-only. Native policy and plist tests. */
#include "../include/cp_app.h"
#include "../include/cp_plist.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
struct context { int fail_acquire,fail_release,fail_stop,fail_promote,starts,stops,resources,shown; };
static int start(void *p,uint32_t g) { struct context *c=p;assert(g);++c->starts;return 0; }
static int stop(void *p,uint32_t g) { struct context *c=p;assert(g);++c->stops;return c->fail_stop; }
static int acquire(void *p,enum cp_app_resource r) { struct context *c=p;assert(!(c->resources&r));if (c->fail_acquire==(int)r) return -1;c->resources|=r;return 0; }
static int release(void *p,enum cp_app_resource r) { struct context *c=p;assert(c->resources&r);if (c->fail_release==(int)r) return -1;c->resources&=~r;return 0; }
static int promote(void *p,uint32_t g) { struct context *c=p;assert(g && c->resources==7);++c->shown;return c->fail_promote; }
static void setup(struct cp_app *a,struct context *c)
{ struct cp_app_backend b;memset(c,0,sizeof(*c));memset(&b,0,sizeof(b));b.context=c;b.start=start;b.stop=stop;b.acquire=acquire;b.release=release;b.promote=promote;assert(!cp_app_init(a,&b,1)); }
static void policy_tests(void)
{
    struct cp_app a;struct context c;uint32_t old;unsigned r;
    setup(&a,&c);assert(!cp_app_phone(&a,1,2) && !c.starts);assert(!cp_app_source(&a,1,3) && c.starts==1);assert(!cp_app_source(&a,1,4) && c.starts==1);assert(cp_app_first_frame(&a,a.generation,5)<0 && !c.resources);assert(!cp_app_authenticated(&a,a.generation,6));assert(!cp_app_first_frame(&a,a.generation,7) && a.state==CP_APP_ACTIVE && c.shown==1);assert(!cp_app_source(&a,0,8) && !c.resources && c.stops==1);old=a.generation;assert(!cp_app_source(&a,1,9) && a.generation!=old);assert(cp_app_first_frame(&a,old,10)==1 && !c.resources);assert(!cp_app_phone(&a,0,11) && a.state==CP_APP_WAIT_PHONE && c.stops==2);
    setup(&a,&c);assert(!cp_app_source(&a,1,2) && a.state==CP_APP_WAIT_PHONE);assert(!cp_app_phone(&a,1,3));assert(!cp_app_tick(&a,30003) && a.state==CP_APP_BLOCKED && c.stops==1);assert(!cp_app_phone(&a,1,30004) && c.starts==1);assert(!cp_app_source(&a,0,30005));assert(!cp_app_source(&a,1,30006) && c.starts==2);assert(cp_app_tick(&a,1)<0);assert(!cp_app_shutdown(&a,30007));
    for (r=1;r<=4;r*=2) { setup(&a,&c);c.fail_acquire=(int)r;assert(!cp_app_source(&a,1,2));assert(!cp_app_phone(&a,1,3));assert(!cp_app_authenticated(&a,a.generation,4));assert(cp_app_first_frame(&a,a.generation,5)<0 && !c.resources && a.state==CP_APP_BLOCKED && c.stops==1 && !c.shown); }
    setup(&a,&c);c.fail_promote=1;assert(!cp_app_source(&a,1,2));assert(!cp_app_phone(&a,1,3));assert(!cp_app_authenticated(&a,a.generation,4));assert(cp_app_first_frame(&a,a.generation,5)<0 && !c.resources && a.state==CP_APP_BLOCKED);
    setup(&a,&c);assert(!cp_app_source(&a,1,2));assert(!cp_app_phone(&a,1,3));assert(!cp_app_authenticated(&a,a.generation,4));assert(!cp_app_first_frame(&a,a.generation,5));assert(!cp_app_focus_lost(&a,6) && !c.resources && a.state==CP_APP_BLOCKED);
    setup(&a,&c);assert(!cp_app_source(&a,1,2));assert(!cp_app_phone(&a,1,3));assert(!cp_app_authenticated(&a,a.generation,4));assert(!cp_app_first_frame(&a,a.generation,5));c.fail_release=CP_APP_DISPLAY;assert(cp_app_shutdown(&a,6)<0 && a.state==CP_APP_FAULT && c.resources==1);assert(cp_app_source(&a,1,7)<0 && c.starts==1);
    setup(&a,&c);assert(!cp_app_source(&a,1,2));assert(!cp_app_phone(&a,1,3));c.fail_stop=1;assert(cp_app_phone(&a,0,4)<0 && a.state==CP_APP_FAULT && a.session);assert(cp_app_source(&a,0,5)<0 && c.starts==1);
    setup(&a,&c);assert(!cp_app_source(&a,1,2));assert(!cp_app_phone(&a,1,3));assert(!cp_app_failed(&a,a.generation,4));old=a.generation;assert(!cp_app_retry(&a,5) && c.starts==2 && a.generation!=old);assert(cp_app_authenticated(&a,old,6)==1);assert(!cp_app_shutdown(&a,7));
    puts("PASS ami_policy_scenarios=10 actual_mmi_events=not_connected");
}
static unsigned char *readfile(const char *name,size_t *length)
{ FILE *f=fopen(name,"rb");unsigned char *p=malloc(131073);assert(f && p);*length=fread(p,1,131073,f);assert(!ferror(f) && *length<=131072);fclose(f);return p; }
static void writefile(const char *name,const void *data,size_t length)
{ FILE *f=fopen(name,"wb");assert(f && fwrite(data,1,length,f)==length);assert(!fclose(f)); }
int main(int argc,char **argv)
{
    struct cp_plist *p=malloc(sizeof(*p));unsigned char *in,*out=malloc(262144);size_t n,w;int rc;
    assert(p && out);
    if (argc==5 && !strcmp(argv[1],"plist")) {
        in=readfile(argv[2],&n);rc=cp_plist_parse(p,in,n);free(in);if (rc) { free(out);free(p);return 3; }
        if (strcmp(argv[3],"-")) { assert(!cp_plist_xml(p,out,262144,&w));writefile(argv[3],out,w); }
        assert(!cp_plist_binary(p,out,262144,&w));writefile(argv[4],out,w);free(out);free(p);return 0;
    }
    policy_tests();free(out);free(p);return 0;
}
