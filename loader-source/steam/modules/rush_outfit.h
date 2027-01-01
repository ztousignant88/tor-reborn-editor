/* Rush enemy loadouts. Included after rush_hall.h and rush_event.h by rush_mode.h.
 * Resolve only automatic slots, once, before the native unit build and qs_note.
 * No changes to character stats, skill ranks, loot bytes or the run's RNG. */
#ifndef RUSH_OUTFIT_H
#define RUSH_OUTFIT_H

static int ro_ordinary(const RushCard *card, unsigned i, const uint8_t *row) {
    if (i >= card->foes || card->foe_row[i] >= rush_data.n_foes || rush_leads(card,i) ||
        row[0x10] != 2 || !row[0x1c] || row[6] == RUSH_OGRE ||
        (card->what == EV_THREE && i >= ev_half(card))) return 0;
    const RushFoe *f = rush_data.foes + card->foe_row[i];
    if (row[6] != f->job || re_u16(row+2) != re_u16(f->row+2)) return 0;
    if (pf.on && (pf.on->feat == RX_SMITH || pf.on->feat == RX_PAIRED ||
        pf.on->feat == RX_DEAD || (pf.on->feat == RX_GONE && pf.called[i][0]))) return 0;
    return 1;
}
static unsigned ro_wide(unsigned level) {
    return level < 30 ? 0 : level < 37 ? 25 : level < 42 ? 50 :
           level < 45 ? 70 : level < 50 ? 85 : 100;
}
/* 117 direct base/+1 pairs in the Steam item table. Only these consecutive
 * pairs share a ticket. Never infer a pair from adjacent stats or tiers. */
static int ro_pair(unsigned id) {
    static const uint16_t runs[][2] = {
        {1,15},{28,42},{53,67},{86,100},{113,127},{140,154},{167,167},{171,181},
        {248,258},{273,275},{293,297},{313,325},{340,354},{367,371},{397,411},
        {427,435},{443,457},{488,500},{512,520}
    };
    for (unsigned i = 0; i < sizeof runs/sizeof *runs; ++i) {
        if (id < runs[i][0]) return 0;
        if (id <= runs[i][1]) return !((id-runs[i][0]) & 1);
    }
    return 0;
}
static unsigned ro_plus(unsigned kind, unsigned level) {
    const unsigned last = kind == 27 ? 37 : kind == 23 ? 42 :
        kind == 24 || kind == 25 || kind == 12 || kind == 14 || kind == 16 ? 45 :
        kind == 3 || kind == 18 ? 47 : 50;
    static const uint8_t rate[] = {5,10,15,20,25,30,40,50,65,80};
    if (level >= 50 || level > last) return 100;
    return level+9 < last ? 0 : rate[level+9-last];
}
static uint32_t ro_mix(uint32_t n) {
    n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16;
    return n ? n : 1;
}
static uint32_t ro_seed(const RushCard *card) {
    uint32_t n = ro_mix(0x6728894bu ^ (uint32_t)card->map << 16 ^ card->start);
    for (unsigned i = 0; i < card->foes; ++i)
        n = ro_mix(n ^ card->foe_row[i] ^ (uint32_t)card->foe_tile[i][0] << 16 ^ (uint32_t)card->foe_tile[i][1] << 24);
    return n;
}
typedef struct {
    EsTable gear;
    const uint8_t *ch, *job;
    unsigned level, sheet, element, skill, weapon, caster, healer, ranged;
} RoWearer;
static const uint8_t *ro_item(const RoWearer *w, unsigned id) {
    return w->gear.rows + w->gear.stride*id;
}
static unsigned ro_minimum(const uint8_t *a, unsigned id) {
    const unsigned rule = ee_override(id);
    if ((rule & EE_HAS_ALLOWED) && !(rule & EE_ALLOW)) return 255;
    return a[96] == 255 ? 255 : rule & EE_HAS_LEVEL ? rule & 255 : a[96];
}
static int ro_fits(const RoWearer *w, unsigned slot, unsigned id) {
    if (!id || id >= w->gear.count) return 0;
    const uint8_t *a = ro_item(w,id);
    if (ro_minimum(a,id) > w->level) return 0;
    if (slot < 6) {
        const unsigned was = re_u16(w->ch+0x54+slot*2);
        if (!was || was >= w->gear.count) return 0;
        const uint8_t *b = ro_item(w,was);
        if (a[2] != b[2] || a[13] != b[13]) return 0;
        if (rd_is_weapon(a[2]) && (!(w->skill >> a[2] & 1) || rv_magic_weapon(a) != rv_magic_weapon(b) ||
            !rd_swings(w->sheet,w->ch[0x49],a))) return 0;
    } else if (a[2] != 29) return 0;
    const struct { const uint8_t *unit; const void *pool; uint32_t slot, flags; const uint8_t *job; }
        req = {w->ch, NULL, slot, 0, w->job};
    return ((uint8_t (*)(const void *,const uint8_t *,uint16_t))(mm_base+EE_ELIGIBLE))(&req,a,(uint16_t)id);
}
static int ro_stat_ring(unsigned id) { return id >= 537 && id <= 557 && (id & 1); }
static unsigned ro_accessory(const RoWearer *w, unsigned old, uint32_t *rng) {
    unsigned ring = ro_stat_ring(old) ? old+1 : w->caster ? (w->healer ? 554 : 552) : w->ranged ? 546 : 538;
    unsigned other = 0;
    if (w->caster && w->level >= 37 && w->element && w->element <= 8) {
        other = 575+w->element;
    } else if (!w->caster && w->level >= 45 && w->weapon && (w->skill >> w->weapon & 1)) {
        /* Proficiency is on the earring itself, e.g. Stalker's for bows. */
        for (unsigned i = 559; i <= 575; ++i)
            if (re_u16(ro_item(w,i)+76) == w->weapon) { other = i; break; }
    }
    if (other && ro_fits(w,6,other) && (!ro_fits(w,6,ring) || es_choose(rng,w->caster ? 3 : 2))) return other;
    return ro_fits(w,6,ring) ? ring : old;
}
/* The highest suitable tier wins. Weight matching pieces within that tier.
 * Keep the two Alluring variants on one ticket, with specialist legwear first. */
static unsigned ro_tier(const RoWearer *w, unsigned id, const uint8_t *a) {
    unsigned tier = ro_minimum(a,id);
    if (a[2] == 27 && (id == 396 || id == 533)) tier = min(tier,45u);
    if (w->caster && id == (w->healer ? 522u : 523u)) tier = 50;
    return tier;
}
static unsigned ro_weight(const RoWearer *w, unsigned id, const uint8_t *a) {
    unsigned weight = 1;
    if (id >= 461 && id <= 484) {
        if ((id <= 468 && w->caster) || (id >= 469 && id <= 476 && w->ranged) ||
            (id >= 477 && !w->caster && !w->ranged)) weight *= 3;
        if ((id-461)%8+1 == w->element) weight *= 6;
    }
    if (w->ranged && (id == 506 || id == 511 || id == 534)) weight *= 8;
    if (w->caster && id == (w->healer ? 522u : 523u)) weight *= 8;
    if (rd_is_weapon(a[2]) && a[57] && a[57] == w->element) weight *= 2;
    return weight;
}
static unsigned ro_choose(const RoWearer *w, unsigned slot, unsigned was, uint32_t *rng) {
    const uint8_t *base = ro_item(w,was);
    const unsigned kind = base[2];
    unsigned best = 0, total = 0, pick = was, alluring = 0;
    for (unsigned id = 1; id <= 534; ++id) {
        const uint8_t *a = ro_item(w,id);
        if (a[2] != kind || a[13] != base[13] || a[80] || a[81] || id == 385 || id == 386 || id == 394 ||
            ee_heavenly_weapon(id) || ee_movement(kind,re_u16(a+134)) || ro_pair(id-1)) continue;
        const unsigned tier = ro_tier(w,id,a);
        if (tier < best || ro_minimum(a,id) > w->level) continue;
        if (rd_is_weapon(kind)) {
            if (rv_weapon_score(a,w->ch[0x49]) < rv_weapon_score(base,w->ch[0x49])) continue;
        } else if (a[26] < base[26]) continue;
        if (!ro_fits(w,slot,id)) continue;
        if (tier > best) { total = 0; best = tier; alluring = 0; }
        if (id == 395 || id == 396 || id == 487 || id == 533) {
            if (alluring) { if (pick == alluring && es_choose(rng,2)) pick = id; continue; }
            alluring = id;
        }
        const unsigned weight = ro_weight(w,id,a);
        total += weight;
        if (es_choose(rng,total) < weight) pick = id;
    }
    return pick;
}

/* Each special item gets a single ticket, irrespective of bearer count.
 * A set bit denotes a legal bearer in the original, pre-upgrade formation. */
enum { RO_CREST, RO_HEAVENLY, RO_UNIQUE, RO_MOVE, RO_FAMILIES };
static const uint16_t ro_special[] = {
    590,
    24,49,77,110,137,165,188,219,243,270,312,338,
    25,75,76,78,79,80,81,109,133,160,189,277,424,439,440,460,486,505,
    524,525,526,584,585,586
};
enum { RO_ITEMS = sizeof ro_special/sizeof *ro_special };
typedef struct { uint32_t can; uint8_t slot; } RoTicket;
static unsigned ro_family(unsigned id) {
    return id == EE_CREST_ID ? RO_CREST : ee_heavenly_weapon(id) ? RO_HEAVENLY :
           id >= 524 ? RO_MOVE : RO_UNIQUE;
}
static int ro_moves(unsigned id, unsigned move) {
    if (id == 524 || id == 584) return move != 4 && move != 5 && move != 6;
    if (id == 525 || id == 585) return move != 4 && move != 5;
    if (id == 526 || id == 586) return move != 4;
    return 1;
}
static void ro_offer(RoTicket *tickets, const RoWearer *w, unsigned i, unsigned open) {
    for (unsigned k = 0; k < RO_ITEMS; ++k) {
        const unsigned id = ro_special[k], kind = ro_item(w,id)[2];
        const unsigned slot = rd_is_weapon(kind) ? 0 : kind == 22 ? 1 : kind == 23 ? 2 :
            kind == 24 ? 3 : kind == 25 ? 4 : kind == 27 ? 5 : 6;
        if (!(open >> slot & 1) || !ro_moves(id,w->ch[0x4b]) || !ro_fits(w,slot,id)) continue;
        if ((ee_options & EE_FORCE_CREST) && slot == 6) continue;
        tickets[k].can |= 1u << i;
        tickets[k].slot = (uint8_t)slot;
    }
}
static int ro_hit(uint32_t seed, unsigned family) {
    static const unsigned odds[] = {5,200,250,300};  /* per thousand battles */
    uint32_t roll = ro_mix(seed ^ (family+1)*0x9e3779b9u);
    return es_choose(&roll,1000) < odds[family];
}
static void ro_award(uint8_t *rows, RoTicket *tickets, uint32_t seed) {
    uint32_t used = 0, reserved[7] = {0};
    for (unsigned family = 0; family < RO_FAMILIES; ++family) {
        if (!ro_hit(seed,family)) continue;
        uint32_t rng = ro_mix(seed ^ (family+1)*0x85ebca6bu);
        unsigned pick = RO_ITEMS, choices = 0;
        for (unsigned k = 0; k < RO_ITEMS; ++k) {
            if (ro_family(ro_special[k]) != family) continue;
            tickets[k].can &= ~reserved[tickets[k].slot];
            if (tickets[k].can && !es_choose(&rng,++choices)) pick = k;
        }
        if (pick == RO_ITEMS) continue;
        const RoTicket win = tickets[pick];
        const uint32_t who = (win.can & ~used) ? win.can & ~used : win.can;
        unsigned at = 0, n = 0;
        for (unsigned i = 0; i < RUSH_FOES; ++i)
            if ((who >> i & 1) && !es_choose(&rng,++n)) at = i;
        memcpy(rows+196*at+RD_GEAR+4*win.slot,ro_special+pick,2);
        reserved[win.slot] |= 1u << at;
        used |= 1u << at;
    }
}
static void rush_outfit(uint8_t *rows, const RushCard *card, unsigned level, unsigned count) {
    const int twins = rk_is(RX_SHADOW);
    if (!level || level > 50 || card->foes > RUSH_FOES || (!twins && level < 28 && !(ee_options & ~EE_FORCE_CREST))) return;
    const EsTable gear = es_table(EE_EQUIPMENT_TABLE,152), jobs = es_table(EE_CLASS_TABLE,0x61);
    if (!gear.rows || gear.count <= EE_CREST_ID || gear.stride != 152 || !jobs.rows) return;
    const uint32_t seed = ro_seed(card);
    RoTicket tickets[RO_ITEMS] = {0};
    uint32_t copy = 0;
    for (unsigned i = 0; i < min(count,(unsigned)card->foes); ++i) {
        uint8_t *row = rows+196*i;
        if ((copy >> i) & 1u) continue;
        if (!ro_ordinary(card,i,row)) continue;
        const uint32_t unit = ro_mix(seed ^ (i+1)*0x27d4eb2du);
        uint32_t rng = unit;
        const int wide = es_choose(&rng,100) < ro_wide(level);
        _Alignas(16) uint8_t ch[0x800];
        const int before = ee_preview;
        ee_preview = 1;
        fk_build(ch,row,level);
        ee_preview = before;
        if (ch[0x49] >= jobs.count || ch[0x49] != row[6] || ch[0x50] != 2 || ch[0x4a] != level) continue;
        const unsigned main = re_u16(ch+0x54);
        if (main >= gear.count) continue;
        const uint8_t *a = gear.rows+main*gear.stride;
        const unsigned role = rv_role(ch[0x49]);
        RoWearer w = {gear,ch,jobs.rows+ch[0x49]*jobs.stride,level,re_u16(row+2),row[0x98],0,a[2],
                      role == 4 || role == 8 || rv_magic_weapon(a),role == 8,role == 2 || (a[2] >= 17 && a[2] <= 20)};
        for (unsigned j = 0; j < 4; ++j) {
            const unsigned skill = re_u16(ch+0xc0+6*j);
            if (rd_is_weapon(skill)) w.skill |= 1u << skill;
        }
        uint16_t result[7];
        unsigned open = 0, changed = 0;
        for (unsigned s = 0; s < 7; ++s) {
            const unsigned lock = re_u16(row+RD_GEAR+4*s), old = re_u16(ch+0x54+2*s);
            result[s] = (uint16_t)(lock ? lock : old);
            if (lock && !(s == 6 && ro_stat_ring(lock))) continue;
            if (old >= gear.count || (s < 6 && !old) || (s == 6 && old && !ro_stat_ring(old))) continue;
            open |= 1u << s;
            uint32_t draw = ro_mix(unit ^ (s+1)*0x165667b1u);
            unsigned id = old;
            if (s == 6) {
                if (wide) id = ro_accessory(&w,old,&draw);
            } else {
                if (wide) id = ro_choose(&w,s,old,&draw);
                uint32_t upgrade = ro_mix(unit ^ (s+1)*0xd3a2646cu);
                if (ro_pair(id) && es_choose(&upgrade,100) < ro_plus(ro_item(&w,id)[2],level) &&
                    ro_fits(&w,s,id+1)) ++id;
            }
            result[s] = (uint16_t)id;
            changed |= id != old;
        }
        if (level == 50) ro_offer(tickets,&w,i,open);
        /* A real shadow is marked by fd_dress. Even at low levels freeze
         * the native roll once so Reborn cannot reroll the second weapon. */
        if (twins && !(i & 1) && i+1 < min(count,(unsigned)card->foes) &&
            pf.called[i+1][0] && card->foe_row[i] == card->foe_row[i+1])
            copy |= 1u << (i+1);
        else if (!changed && level < 50 && !(ee_options & ~EE_FORCE_CREST)) continue;
        /* As for player copies, turn off gear autoload once resolved. Leave
         * authored locks and both drop bytes of every item exactly as given. */
        row[0x1c] = 0;
        for (unsigned s = 0; s < 7; ++s) memcpy(row+RD_GEAR+4*s,result+s,2);
        if (!result[6] && (ee_options & (EE_ACCESSORIES|EE_MOVEMENT|EE_OVERRIDES))) {
            const uint16_t empty = 999;
            memcpy(row+RD_GEAR+24,&empty,2);
        }
    }
    if (level == 50) ro_award(rows,tickets,seed);
    /* A pair enters the special gear draws once. Copy the final item IDs
     * only. Each actor keeps its own drops, position, facing and artwork. */
    for (unsigned i = 1; copy && i < card->foes; i += 2) if ((copy >> i) & 1u) {
        uint8_t *shadow = rows + 196*i;
        shadow[0x1c] = 0;
        for (unsigned s = 0; s < 7; ++s)
            memcpy(shadow+RD_GEAR+4*s, shadow-196+RD_GEAR+4*s, 2);
    }
}
#endif

