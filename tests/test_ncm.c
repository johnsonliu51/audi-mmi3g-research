/* SPDX-License-Identifier: GPL-3.0-only */
/* Synthetic USB completions. No captured traffic or device identifiers. */
#include <assert.h>
#include "ncm_ntb16.h"
#include "rx_trace.h"

static struct mmi_ncm_stream stream;
static unsigned char frame[36] = { 2, 1, 2, 3, 4, 5 };
static unsigned char wire[128];
static size_t length;
static unsigned delivered;

static int receive(void *context, const unsigned char *data, size_t size)
{
    assert(size == sizeof frame && !memcmp(frame, data, size));
    ++delivered;
    return context != NULL;
}

static void reset(void *context)
{
    delivered = 0;
    assert(!mmi_ncm_stream_init_duplex(&stream, 64, 512, receive, context));
    length = mmi_ntb16_encode(wire, sizeof wire, frame, sizeof frame, 0, 64);
    assert(length == 65 && wire[64] == 0);
}

static void split_and_padding(void)
{
    size_t split;
    for (split = 1; split < 65; ++split) {
        reset(NULL);
        assert(!trace_feed(&stream, wire, split));
        assert(!trace_feed(&stream, wire + split, length - split));
        assert(delivered == 1 && !mmi_ncm_stream_finish(&stream));
    }
    reset(NULL);
    assert(mmi_ncm_stream_encode(&stream, wire, sizeof wire, frame, sizeof frame) == 64);
    assert(!trace_feed(&stream, wire, 11));
    assert(mmi_ncm_stream_finish(&stream) < 0);
}

static void discard_and_recover(void)
{
    unsigned char orphan[2845] = { 1 };
    unsigned i;
    reset(NULL);
    /* An apparent block inside an orphan must never reach the consumer. */
    memcpy(orphan + 50, wire, length);
    assert(!trace_feed(&stream, orphan, sizeof orphan));
    assert(!delivered && stream.orphans == 1);
    assert(!trace_feed(&stream, wire, length));
    assert(delivered == 1 && stream.consecutive == 0);
    for (i = 0; i < 4; ++i)
        assert(!trace_feed(&stream, orphan, sizeof orphan));
    assert(trace_feed(&stream, orphan, sizeof orphan) < 0);
    assert(trace_feed(&stream, wire, length) < 0 && delivered == 1);

    reset(NULL);
    for (i = 0; i < 16; ++i) {
        assert(!trace_feed(&stream, orphan, sizeof orphan));
        assert(!trace_feed(&stream, wire, length));
    }
    assert(trace_feed(&stream, orphan, sizeof orphan) < 0);
    assert(stream.orphans == 16 && delivered == 16);
}

static void fatal_errors(void)
{
    reset(NULL);
    wire[12] = 0;
    assert(trace_feed(&stream, wire, length) < 0);
    assert(!delivered && !stream.orphans);
    assert(!strcmp(stream.reject_reason, "ntb16_directory"));
    reset(&delivered);
    assert(trace_feed(&stream, wire, length) < 0);
    assert(delivered == 1 && !stream.orphans);
    assert(!strcmp(stream.reject_reason, "ethernet_input"));
}

int main(void)
{
    split_and_padding();
    discard_and_recover();
    fatal_errors();
    return 0;
}
