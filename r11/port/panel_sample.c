#define _POSIX_C_SOURCE 200112L
/* Panel snapshot hypothesis from MMI3G-Toolkit #19, comment 7105196180. */
#include "panel_sample.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

#include "panel_snapshot.h"

static volatile sig_atomic_t expired;
static void finish_sample(int sig) { (void)sig; expired = 1; }

int mmi_panel_sample(void)
{
    struct panel_state state;
    struct sigaction action;
    unsigned char frame[256];
    struct timespec pause = {0,20000000};
    int fd, failed = 0;
    ssize_t n;
    memset(&state,0,sizeof state);
    memset(&action,0,sizeof action);
    sigemptyset(&action.sa_mask);
    action.sa_handler=finish_sample;
    if (sigaction(SIGALRM,&action,NULL)) return 2;
    expired=0;
    alarm(12);
    puts("panel_sample=start layout=K0942_3_candidate seconds=12");
    fd=open("/dev/ipc/ch8",O_RDONLY|O_NONBLOCK);
    if(fd<0){printf("panel_open_errno=%d\n",errno);return 2;}
    while (!expired && state.reads<128) {
        n=read(fd,frame,sizeof frame);
        if(n>0) panel_record(&state,frame,(size_t)n);
        else if(n<0 && errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR){
            printf("panel_read_errno=%d\n",errno);failed=1;break;
        } else if (!expired) nanosleep(&pause,NULL);
    }
    close(fd);
    alarm(0);
    printf("panel_result reads=%u matched=%u unmapped=%u\n",state.reads,state.matched,state.rejected);
    return failed?2:(state.matched?0:1);
}
