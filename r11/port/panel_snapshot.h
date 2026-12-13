#ifndef MMI_PANEL_SNAPSHOT_H
#define MMI_PANEL_SNAPSHOT_H
#include <stdio.h>

struct panel_state {
    unsigned reads, matched, rejected, previous, have_previous;
};

static void key_change(unsigned changes, unsigned keys, unsigned mask, const char *name,
                       unsigned dsi_reference, const char *mask_source)
{
    if (changes & mask)
        printf("panel_key candidate=%s edge=%s dsi_reference=%u mask_source=%s\n",
               name, (keys & mask) ? "down" : "up", dsi_reference, mask_source);
}

static void panel_record(struct panel_state *state, const unsigned char *p, size_t size)
{
    unsigned keys, changes;
    ++state->reads;
    if (size != 27) {
        ++state->rejected;
        state->have_previous = 0;
        printf("panel_unmapped read=%u bytes=%lu\n", state->reads, (unsigned long)size);
        return;
    }
    printf("panel_snapshot read=%u keys=%02x%02x%02x%02x vol4=%u vol5=%u dds6=%u dds7=%u joy=%u type=%u mechanism=%u variant=%u\n",
           state->reads,p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7],p[8]>>4,p[14],p[15],p[16]);
    if (p[14]!=1 || p[15]!=1 || p[16]!=3) {
        ++state->rejected;
        state->have_previous = 0;
        return;
    }
    ++state->matched;
    keys = (unsigned)p[0] | ((unsigned)p[1] << 8);
    changes = state->have_previous ? keys ^ state->previous : 0;
    /* These are cross-references, not events received from a DSI listener. */
    key_change(changes, keys, 0x0001, "RADIO",15,"published_mask");
    key_change(changes, keys, 0x0002, "MEDIA",1,"published_mask");
    key_change(changes, keys, 0x0008, "TEL",3,"key_order_inference");
    key_change(changes, keys, 0x0010, "NAV",4,"published_mask");
    key_change(changes, keys, 0x0040, "CAR",6,"published_mask");
    key_change(changes, keys, 0x0200, "SK_NW",8,"published_mask");
    key_change(changes, keys, 0x0400, "SK_SW",9,"published_mask");
    key_change(changes, keys, 0x1000, "SK_NE",11,"published_mask");
    key_change(changes, keys, 0x2000, "SK_SE",12,"published_mask");
    key_change(changes, keys, 0x4000, "BACK",13,"published_mask");
    key_change(changes, keys, 0x8000, "DDS_PUSH",16,"published_mask");
    state->previous = keys;
    state->have_previous = 1;
}

#endif
