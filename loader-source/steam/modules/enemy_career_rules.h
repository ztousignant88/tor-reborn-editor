/* Shared by the deployment scan and the recruitment preview. Class 0 is
 * never valid. Keep one of the 59 saved XP rows free for the active class. */
#ifndef TOR_ENEMY_CAREER_RULES_H
#define TOR_ENEMY_CAREER_RULES_H
enum { EC_CAPACITY = 59, EC_BATTLERS = 64 };
typedef struct {
    const uint8_t *source;
    uint16_t template_id, name_id, slots[LOADOUT_SLOTS];
    uint8_t count, rating, generated, versus, classes[EC_CAPACITY], levels[EC_CAPACITY];
    uint8_t origin[LOADOUT_SLOTS]; /* Index in classes[], zero for the active class. */
    uint16_t group[LOADOUT_SLOTS];
    uint32_t seed;
} EcProfile;

static unsigned ec_ratings[5][2];
static uint8_t ec_extras[] = {0, 1, 2, 2, 3, 4, 5, 6, 8, 12, EC_CAPACITY - 1};
static uint8_t ec_percent[] = {0, 30, 40, 50, 60, 65, 70, 80, 90, 95, 100};
static int ec_enabled;
static uint32_t ec_skill_seed;
static void ec_versus(uint8_t *unit, const uint8_t *source);
static void ec_bind_entry(const uint8_t *character, const uint8_t *unit);
static EcProfile *ec_prepare(uint8_t *unit, const EsTable *classes,
                             const EsTable *templates, const EsTable *skills);
static void ec_note(EcProfile *profile, const uint8_t *unit);

static unsigned ec_rating_for(unsigned chapter, int scaled) {
    return chapter >= 1 && chapter <= 5 ? ec_ratings[chapter - 1][!!scaled] : 0;
}

static void ec_assign(EcProfile *p, unsigned cls, unsigned level,
                      unsigned rating, uint8_t *pool, unsigned size) {
    if (!level || !cls || rating > 10) return;
    p->rating = (uint8_t)rating;
    p->count = 1;
    p->classes[0] = (uint8_t)cls;
    if (level > 50) level = 50;
    p->levels[0] = (uint8_t)level;
    /* Draw without replacement. Ratings with the same count use the same
     * class list for this actor, independent of the campaign RNG. */
    for (unsigned i = 0; size && i < ec_extras[rating]; i++) {
        unsigned pick = es_choose(&p->seed, size);
        unsigned n = p->count++;
        p->classes[n] = pool[pick];
        pool[pick] = pool[--size];
        p->levels[n] = (uint8_t)((level * ec_percent[rating] + 99) / 100);
    }
}

static int ec_has(const uint8_t *bits, unsigned id) {
    return id && id < ES_BITMAP_CAPACITY && (bits[id >> 3] & (1u << (id & 7)));
}
#endif
