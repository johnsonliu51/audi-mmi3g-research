/* Compile with the actual receiver function included by test_usb_close_order.py. */
#include <stdio.h>
#include <string.h>
static char calls[32];
static const char *scenario;
static int used;
static int record(char event)
{
    calls[used++] = event;
    return 0;
}
static int matches(const char *name) { return strcmp(scenario, name) == 0; }
static int abort_pipe(void *p) { record('a'); return matches("abort_error"); }
static int close_pipe(void *p) { record('c'); return matches("pipe_error"); }
static int detach(void *p) { record('d'); return matches("detach_error"); }
static int disconnect(void *p) { record('x'); return matches("disconnect_error"); }
static void *free_urb(void *p) { record('u'); return NULL; }
static void free_buffer(void *p) { record('b'); }
static int dlclose(void *p) { return record('l'); }
/* Rename the final C library free. The member name is renamed in both its
 * declaration and its call, so the buffer still uses its own recording stub. */
#define free release_context
struct cp_usb {
    struct {
        int (*abort_pipe)(void *), (*close_pipe)(void *), (*detach)(void *), (*disconnect)(void *);
        void *(*free_urb)(void *);
        void (*free)(void *);
    } a;
    void *in, *out, *control, *device, *connection, *urb, *buffer, *library;
    struct mock_bulk_wait { int pending; } bulk_wait;
};
static void bulk_wait_release(struct mock_bulk_wait *wait) { (void)wait; }
static void release_context(void *p) { record('h'); }
#include "usb-close.inc"

int main(int argc, char **argv)
{
    struct cp_usb u = {{abort_pipe, close_pipe, detach, disconnect, free_urb, free_buffer}};
    if (argc != 2) return 2;
    scenario = argv[1];
    u.library = &u;
    u.bulk_wait.pending = matches("callback_pending");
    if (!matches("no_connection")) u.connection = &u;
    if (u.connection && !matches("no_device")) u.device = &u;
    if (u.device) {
        if (!matches("buffer_only")) u.urb = &u;
        if (!matches("urb_only")) u.buffer = &u;
        if (u.urb && u.buffer) u.in = u.out = u.control = &u;
    }
    cp_usb_close(matches("null") ? NULL : &u);
    printf("calls=%s\n", calls);
    return 0;
}
