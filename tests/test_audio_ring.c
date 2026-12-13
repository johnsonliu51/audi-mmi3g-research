/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <string.h>
#include "audio_ring.h"

static struct audio_ring ring;
static unsigned char pcm[AUDIO_CAP], out[AUDIO_CAP];

int main(void)
{
    unsigned i;
    const unsigned char tail[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
    assert(audio_init(&ring, 8000, 0) < 0);
    assert(!audio_init(&ring, 44100, 0));
    assert(audio_read(&ring, 0, out, AUDIO_HEAD + 4) == AUDIO_HEAD);
    assert(!memcmp(out, "RIFF", 4) && !memcmp(out + 8, "WAVE", 4));
    assert(audio_read(&ring, AUDIO_HEAD, out, 4) == -2);
    assert(audio_append(&ring, pcm, 3) < 0);
    for (i = 0; i < AUDIO_CAP; ++i) pcm[i] = (unsigned char)i;
    assert(audio_append(&ring, pcm, AUDIO_CAP - 4) == AUDIO_CAP - 4);
    assert(audio_append(&ring, tail, 8) == 0);
    /* A metadata probe must not release space the player has yet to read. */
    assert(audio_read(&ring, AUDIO_HEAD + 2 * AUDIO_CAP, out, 4) == 4);
    assert(!ring.consumed && !memcmp(out, "\0\0\0\0", 4));
    assert(audio_read(&ring, AUDIO_HEAD, out, 4) == 4);
    assert(audio_append(&ring, tail, 8) == 8);
    assert(audio_read(&ring, AUDIO_HEAD, out, 4) < 0);
    assert(audio_read(&ring, AUDIO_HEAD + 4, out, AUDIO_CAP) == AUDIO_CAP);
    assert(!memcmp(out, pcm + 4, AUDIO_CAP - 8));
    assert(!memcmp(out + AUDIO_CAP - 8, tail, 8));
    assert(ring.consumed == ring.produced);

    assert(!audio_init(&ring, 48000, 1));
    assert(ring.produced == 288000);
    assert(audio_read(&ring, AUDIO_HEAD + ring.produced, out, 4) == 0);
    return 0;
}
