/* Compile with -Iloader-source/<profile>/modules and run for each profile. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned char mm_base[0x400000];
static unsigned char initial[sizeof mm_base];
static const char *last_log;
static int writes, fail_at, fail_after_copy;
static int refuse_rollback;

static void mm_log(const char *message) { last_log = message; }

static int mm_write(void *address, const void *data, size_t size) {
    writes++;
    if (writes == fail_at && !fail_after_copy) return 0;
    if (refuse_rollback && writes == fail_at + 1) return 0;
    memcpy(address, data, size);
    return writes != fail_at;
}

#include "buff_card_spawns.c"

static void reset(void) {
    memcpy(mm_base, initial, sizeof mm_base);
    writes = fail_at = fail_after_copy = refuse_rollback = 0;
    last_log = "";
}

int main(void) {
    const size_t count = sizeof mm_card_sites / sizeof mm_card_sites[0];
    assert(count == 4);
    for (size_t i = 0; i < count; i++) {
        const mm_card_site *s = &mm_card_sites[i];
        assert(s->rva + s->length <= sizeof initial);
        memcpy(initial + s->rva, s->expected, s->length);
    }
    reset();
    mm_disable_buff_card_spawns();
    assert(writes == (int)count && strstr(last_log, "disabled"));
    for (size_t i = 0; i < count; i++) {
        const mm_card_site *s = &mm_card_sites[i];
        assert(mm_base[s->rva + s->jump] == 0xeb);
        mm_base[s->rva + s->jump] = s->expected[s->jump];
    }
    assert(memcmp(mm_base, initial, sizeof initial) == 0);

    for (size_t i = 0; i < count; i++) {
        reset();
        mm_base[mm_card_sites[i].rva] ^= 1;
        mm_disable_buff_card_spawns();
        assert(writes == 0 && strstr(last_log, "differs"));
        for (int after_copy = 0; after_copy <= 1; after_copy++) {
            reset();
            fail_at = (int)i + 1;
            fail_after_copy = after_copy;
            mm_disable_buff_card_spawns();
            assert(memcmp(mm_base, initial, sizeof initial) == 0);
            assert(strstr(last_log, "original branches restored"));
        }
    }

    reset();
    fail_at = (int)count;
    fail_after_copy = refuse_rollback = 1;
    mm_disable_buff_card_spawns();
    assert(strstr(last_log, "rollback failed"));
    /* A failed restore of the last site must still restore all earlier sites. */
    const mm_card_site *last = &mm_card_sites[count - 1];
    assert(mm_base[last->rva + last->jump] == 0xeb);
    mm_base[last->rva + last->jump] = last->expected[last->jump];
    assert(memcmp(mm_base, initial, sizeof initial) == 0);
    puts("All four card sites, version checks and rollback cases passed.");
    return 0;
}
