/* Only a committed trail or disappearance can overflow. Use the pickup path from
 * 0x364300, once per item, on the battle party (including the game's conversion to
 * Goth for surplus). The DropItemMenu is display only, as in Steal. Never feed a
 * receipt back to the regular bag coordinator, which would pay it again. */
typedef struct { uint16_t item, quantity; uint8_t special, pad; } LbEntry;
typedef struct { uint32_t count; LbEntry entries[512]; uint32_t delay; uint8_t flag, pad[3]; } LbPopup;
typedef struct { char *text; uint32_t duration; uint16_t style; uint8_t zero, flag, replace; } LbToast;
_Static_assert(sizeof(LbEntry) == 6 && offsetof(LbPopup, delay) == 0xc04 && sizeof(LbPopup) == 0xc0c, "DropItemMenu");
_Static_assert(offsetof(LbToast, replace) == 0x10, "battle message");
static struct {
    LbPopup popup;
    unsigned surplus, goth, received, polls;
    int shown, seen, message;
    uint64_t since;
    uint8_t *job, *battle;
    LbToast toast;
    char text[120];
} lb_note;
static void lb_reset(void) {
    memset(&lb, 0, sizeof lb);
    memset(&lb_note, 0, sizeof lb_note);
}
static void lb_received(uint16_t id) {
    LbPopup *p = &lb_note.popup;
    unsigned j = 0;
    while (j < p->count && p->entries[j].item != id) ++j;
    if (j == p->count) p->entries[p->count++] = (LbEntry){id, 0, 0, 0};
    ++p->entries[j].quantity;
    ++lb_note.received;
}
static int lb_insert(void *things, unsigned k, const LbStack *s, unsigned number) {
    return ((uint8_t (*)(void *, unsigned, uint16_t, uint8_t, uint8_t))(mm_base + 0x39fed0))(things, k, s->id, s->count, (uint8_t)number);
}
static unsigned lb_direct(uint8_t *battle, unsigned who, unsigned n) {
    if (!n || battle != rv_ptr(mm_base + 0xd6ad30) || battle[0x2e4e] || lb_note.job) return 0;
    uint8_t *party = rv_ptr(battle + 0x1b68);
    if (!party || !mm_readable(party, 0x64)) return 0;
    uint8_t scratch[8 * LB_THINGS] = {0};
    unsigned paid = 0;
    for (; paid < n && lb.gone[who] < LB_STACKS; ++paid) {
        const LbStack *s = &lb.stack[who][lb.gone[who]];
        /* The insert checks the goods' story flags. Never bypass those on a full field. */
        if (!s->count || !rg_good(s->id) || !lb_insert(scratch, paid, s, LB_FIRST)) break;
        lb_note.battle = battle;
        ++lb.gone[who];
        for (unsigned j = 0; j < s->count; ++j) {
            uint8_t result[8] = {0};
            ((void *(*)(void *, void *, unsigned, uint16_t, void *))(mm_base + 0x39daa0))(party, result, 1, s->id, battle);
            if (result[2]) lb_received(s->id);
            else { ++lb_note.surplus; lb_note.goth += rv_u32(result + 4); }
        }
        rush_log("Rush: no bag space, carrier %u direct pickup %u x%u.", who, s->id, s->count);
    }
    return paid;
}

static int lb_status(void) {
    return lb_note.message ? ((int (*)(int))(mm_base + 0x2fc6b0))(0) : ((int (*)(void))(mm_base + 0x2ebb30))();
}
static void lb_show(void) {
    lb_note.seen = lb_note.polls = 0;
    lb_note.since = rush_ms();
    lb_note.shown = 1;
    if (!lb_note.message) {
        lb_note.popup.delay = 120;
        ((void (*)(const LbPopup *))(mm_base + 0x2ebc40))(&lb_note.popup);
        rush_log("Rush: direct pickup panel, %u kinds, %u items.", lb_note.popup.count, lb_note.received);
    } else {
        if (lb_note.surplus) snprintf(lb_note.text, sizeof lb_note.text, "Inventory full. %u surplus item%s converted to %u Goth.",
                                      lb_note.surplus, lb_note.surplus == 1 ? "" : "s", lb_note.goth);
        else snprintf(lb_note.text, sizeof lb_note.text, "Picked up %u item%s from the battlefield.", lb_note.received, lb_note.received == 1 ? "" : "s");
        lb_note.toast = (LbToast){lb_note.text, 180, 0x100, 0, 1, 0};
        ((void (*)(LbToast *, int))(mm_base + 0x2fc6d0))(&lb_note.toast, 0);
    }
}
/* Both native parent queues recheck child readiness after the child updates.
 * Only the paying child waits. The flight has already released its effects,
 * the end-turn event retains its three stock ticks. No new queue entries. */
static void *lb_flight_methods[7], *lb_turn_methods[7];
static void lb_idle(void *job) { (void)job; }
static uint8_t lb_closed(uint8_t *job) {
    const int turn = rv_ptr(job) == (uint8_t *)lb_turn_methods;
    const int ready = !turn || !rv_u32(job + 0x10);
    if (job != lb_note.job) return (uint8_t)ready;
    if (lb_note.battle != rv_ptr(mm_base + 0xd6ad30) || rush_ms() - lb_note.since > 30000) {
        rush_log("Rush: direct pickup UI wait released.");
    } else {
        const int idle = lb_status() == 1;
        if (!lb_note.shown) {
            if (idle) lb_show();
            return 0;
        }
        /* Opening is asynchronous. As in Steal, do not mistake the opening frame for a dismissal. */
        if (!idle) { lb_note.seen = 1; return 0; }
        if (!lb_note.seen && ++lb_note.polls < 60) return 0;
        if (!lb_note.message && (lb_note.surplus || !lb_note.seen)) {
            lb_note.message = 1;
            lb_note.shown = 0;
            lb_note.since = rush_ms();
            return 0;
        }
    }
    memset(&lb_note, 0, sizeof lb_note);
    return (uint8_t)ready;
}
static void lb_receipt(uint8_t *job, int flight) {
    if (!lb_note.battle || lb_note.job || !job || lb_note.battle != rv_ptr(mm_base + 0xd6ad30)) return;
    void **methods = flight ? lb_flight_methods : lb_turn_methods;
    void **original = (void **)rv_ptr(job);
    if (original != (flight ? rv_flight_vt : (void **)(mm_base + 0x68c3e8))) {
        rush_log("Rush: unexpected pickup job, showing the receipt without a wait.");
        lb_note.message = !lb_note.popup.count;
        lb_show();
        memset(&lb_note, 0, sizeof lb_note);
        return;
    }
    memcpy(methods, original, 7 * sizeof(void *));
    methods[2] = (void *)lb_closed;
    if (flight) methods[1] = methods[6] = (void *)lb_idle; /* do not repeat command 224 or its teardown */
    memcpy(job, &methods, sizeof methods);
    lb_note.job = job;
    lb_note.message = !lb_note.popup.count;
    lb_note.since = rush_ms();
    if (lb_status() == 1) lb_show();
}
