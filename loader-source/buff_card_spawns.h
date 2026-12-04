/* Only the automatic card worker and destroyed-object drop calls belong here.
 * Forced card requests and defeat rewards have separate entry points. */
typedef struct {
    unsigned int rva;
    unsigned char length, jump;
    unsigned char expected[22];
} mm_card_site;

#ifdef BUFF_CARD_SPAWNS_STEAM
static const mm_card_site mm_card_sites[] = {
    /* Regular cards, up to the stage turn threshold: take the no-spawn exit. */
    {0x360a4e, 22, 20, {0x48, 0x8d, 0x0d, 0xfb, 0x14, 0xb1, 0x00, 0xe8, 0x46, 0xdc, 0xf8,
        0xff, 0x84, 0xc0, 0x74, 0x60, 0xf6, 0x43, 0x20, 0x01, 0x74, 0x5a}},
    /* Regular cards, past the stage turn threshold: stay on the branch above instead of the card-near-unit routine. */
    {0x360a2b, 8, 6, {0x0f, 0xb7, 0x4b, 0x16, 0x3b, 0xc1, 0x7d, 0x1b}},
    /* Destroyed map objects: skip the card, the object is already marked destroyed. */
    {0x35ef8a, 22, 3, {0x83, 0xff, 0x11, 0x74, 0x11, 0x48, 0x8b, 0x8e, 0x50, 0x1b, 0x00,
        0x00, 0x44, 0x8b, 0xc7, 0x8b, 0xd3, 0xe8, 0x10, 0xed, 0x04, 0x00}},
    /* Destroyed objects with durability: skip the card, the object is already destroyed. */
    {0x360fdd, 22, 3, {0x83, 0xff, 0x11, 0x74, 0x11, 0x48, 0x8b, 0x8e, 0x50, 0x1b, 0x00,
        0x00, 0x44, 0x8b, 0xc7, 0x8b, 0xd3, 0xe8, 0xbd, 0xcc, 0x04, 0x00}},
};
#else
static const mm_card_site mm_card_sites[] = {
    /* Regular cards, up to the stage turn threshold: take the no-spawn exit. */
    {0x35dace, 22, 20, {0x48, 0x8d, 0x0d, 0xbb, 0x4f, 0xb2, 0x00, 0xe8, 0x66, 0xec, 0xf8,
        0xff, 0x84, 0xc0, 0x74, 0x60, 0xf6, 0x43, 0x20, 0x01, 0x74, 0x5a}},
    /* Regular cards, past the stage turn threshold: stay on the branch above instead of the card-near-unit routine. */
    {0x35daab, 8, 6, {0x0f, 0xb7, 0x4b, 0x16, 0x3b, 0xc1, 0x7d, 0x1b}},
    /* Destroyed map objects: skip the card, the object is already marked destroyed. */
    {0x35c00a, 22, 3, {0x83, 0xff, 0x11, 0x74, 0x11, 0x48, 0x8b, 0x8e, 0x50, 0x1b, 0x00,
        0x00, 0x44, 0x8b, 0xc7, 0x8b, 0xd3, 0xe8, 0xa0, 0xec, 0x04, 0x00}},
    /* Destroyed objects with durability: skip the card, the object is already destroyed. */
    {0x35e05d, 22, 3, {0x83, 0xff, 0x11, 0x74, 0x11, 0x48, 0x8b, 0x8e, 0x50, 0x1b, 0x00,
        0x00, 0x44, 0x8b, 0xc7, 0x8b, 0xd3, 0xe8, 0x4d, 0xcc, 0x04, 0x00}},
};
#endif

static void mm_disable_buff_card_spawns(void) {
    const unsigned char skip = 0xeb;
    const size_t count = sizeof mm_card_sites / sizeof mm_card_sites[0];
    for (size_t i = 0; i < count; i++) {
        const mm_card_site *site = &mm_card_sites[i];
        if (memcmp(mm_base + site->rva, site->expected, site->length)) {
            mm_log("Buff card spawns: skipped because the native code differs.\r\n");
            return;
        }
    }

    for (size_t i = 0; i < count; i++) {
        const mm_card_site *site = &mm_card_sites[i];
        if (mm_write(mm_base + site->rva + site->jump, &skip, 1)) continue;

        /* mm_write can fail after copying its byte. Include this site in rollback. */
        int restored = 1;
        for (size_t end = i + 1; end > 0; end--) {
            const mm_card_site *previous = &mm_card_sites[end - 1];
            unsigned char *address = mm_base + previous->rva + previous->jump;
            const unsigned char *original = previous->expected + previous->jump;
            if (*address != *original && !mm_write(address, original, 1)) restored = 0;
        }
        if (restored) mm_log("Buff card spawns: runtime patch failed; original branches restored.\r\n");
        else mm_log("Buff card spawns: rollback failed; restart the game.\r\n");
        return;
    }
    mm_log("Buff card spawns: regular spawns and object card drops disabled.\r\n");
}
