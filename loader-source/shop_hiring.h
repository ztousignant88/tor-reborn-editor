/* The ten native class entries feed the generator, list labels and class
   details. The two template relays replace just the randomly picked sheet. */
enum { HIRE_COUNT = 10, HIRE_POOL = 4, HIRE_BANK = HIRE_COUNT / 2 };
enum { HIRE_UNIT_START = 0x260, HIRE_UNIT_STRIDE = 0x1b8 };
enum { HIRE_MAX_CHOICES = 164, HIRE_MONSTER_BANK = 2 };
enum { HIRE_NAME_START = HIRE_UNIT_START + HIRE_COUNT * HIRE_UNIT_STRIDE, HIRE_NAME_STRIDE = 0x3e, HIRE_NAME_BYTES = 56 };
enum { HIRE_PARTY_CORE = 0x40, HIRE_SPELL_SLOTS = 0xfc, HIRE_SONGSTRESS = 62 };

static uint16_t hire_templates[HIRE_COUNT][HIRE_POOL];
static uint32_t hire_name_banks[HIRE_COUNT];
static unsigned hire_active_choices[HIRE_COUNT];
static struct {
    uint32_t klass;
    uint16_t sheets[HIRE_POOL];
    unsigned bank;
    uint8_t clan;
    uint16_t name_id;
    char name[HIRE_NAME_BYTES + 1];
} hire_choices[HIRE_MAX_CHOICES];
static unsigned hire_choice_count;
static uint32_t hire_last_battle;
static uint32_t hire_visit;
static int hire_rotation_enabled;
static int hire_whole_pool;
static int hire_rotate_after_battle;
static int hire_rotate_on_open;
static int hire_rotation_synced;

static const struct { unsigned at; uint8_t original[5]; } hire_generation_calls[] = {
#ifdef SHOP_HIRING_STEAM
    {0x3fc9cb, {0xe8,0xd0,0xce,0xff,0xff}},
    {0x408f6f, {0xe8,0x2c,0x09,0xff,0xff}},
#else
    {0x3f983b, {0xe8,0xe0,0xcf,0xff,0xff}},
    {0x405dcf, {0xe8,0x4c,0x0a,0xff,0xff}},
#endif
};

#ifdef SHOP_HIRING_STEAM
static const unsigned hire_class_table = 0xc9cc18;
static const unsigned hire_generator = 0x3f98a0;
static const unsigned hire_prepare_appearance = 0x3494f0;
static const unsigned hire_campaign = 0x2c80e0;
static const unsigned hire_template_pointer = 0xd68340;
static const unsigned hire_class_pointer = 0xd68338;
static const unsigned hire_commodity_pointer = 0xd68318;
static const unsigned hire_add_party_member = 0x31bd40;
static const unsigned hire_add_item = 0x39d910;
static const unsigned hire_purchase_call = 0x40bf7a;
static const uint8_t hire_purchase_original[] = {0xe8,0xc1,0xfd,0xf0,0xff};
static const unsigned hire_native_format = 0x5c7f0;
static const unsigned hire_bind_picture = 0x2698b0;
static const unsigned hire_size_picture = 0x25e760;
static const unsigned hire_holder_set_data = 0x26f4b0;
static const unsigned hire_renderer_attach = 0xe0700;
static const unsigned hire_sync_picture = 0xcf060;
static const unsigned hire_sync_call = 0xcf4cc;
static const unsigned hire_status_rect_call = 0x3fe586;
static const uint8_t hire_status_rect_original[] = {0xe8,0x05,0x23,0xe6,0xff};
static const unsigned hire_party_sex = 0x333440;
static const unsigned hire_class_name = 0x2d3a40;
static const unsigned hire_class_name_call = 0x3ff0c1;
static const uint8_t hire_class_name_original[] = {0xe8,0x7a,0x49,0xed,0xff};
static const unsigned hire_name_table = 0xd68290;
static const unsigned hire_lookup_name = 0x2d4750;
static const struct { unsigned at; uint8_t original[5]; } hire_art_calls[] = {
    {0x3fcbd9, {0xe8,0x12,0xfc,0xc5,0xff}},
    {0x3fe4f0, {0xe8,0xfb,0xe2,0xc5,0xff}},
    {0x3fe551, {0xe8,0x9a,0xe2,0xc5,0xff}},
    {0x3fe482, {0xe8,0x69,0x55,0xf3,0xff}},
    {0x3fcbe5, {0xe8,0xc6,0xcc,0xe6,0xff}},
    {0x3fe56b, {0xe8,0x40,0xb3,0xe6,0xff}},
    {0x3fcc16, {0xe8,0x25,0x68,0xf3,0xff}},
};
static const uint8_t hire_campaign_signature[] = {0x48,0x8d,0x05,0x19,0xda,0xa1,0x00,0xc3};
static const struct { unsigned at; uint8_t original[12]; } hire_sites[] = {
    {0x3f9b47, {0xb8,0,1,0,0,0x41,0x81,0xc6,0x9f,0,0,0}},
    {0x3f9c4d, {0xb8,0,2,0,0,0x41,0x81,0xc6,0xa3,0,0,0}},
};
#else
static const unsigned hire_class_table = 0xcadab0;
static const unsigned hire_generator = 0x3f6820;
static const unsigned hire_prepare_appearance = 0x346570;
static const unsigned hire_campaign = 0x2c6080;
static const unsigned hire_template_pointer = 0xd78e80;
static const unsigned hire_class_pointer = 0xd78e78;
static const unsigned hire_commodity_pointer = 0xd78e58;
static const unsigned hire_add_party_member = 0x3194f0;
static const unsigned hire_add_item = 0x39a920;
static const unsigned hire_purchase_call = 0x408dc7;
static const uint8_t hire_purchase_original[] = {0xe8,0x24,0x07,0xf1,0xff};
static const unsigned hire_native_format = 0x5bfc0;
static const unsigned hire_bind_picture = 0x267720;
static const unsigned hire_size_picture = 0x25c580;
static const unsigned hire_holder_set_data = 0x26d390;
static const unsigned hire_renderer_attach = 0xdfa30;
static const unsigned hire_sync_picture = 0xce3e0;
static const unsigned hire_sync_call = 0xce84c;
static const unsigned hire_status_rect_call = 0x3fb3ea;
static const uint8_t hire_status_rect_original[] = {0xe8,0xc1,0x32,0xe6,0xff};
static const unsigned hire_party_sex = 0x3305e0;
static const unsigned hire_class_name = 0x2d19e0;
static const unsigned hire_class_name_call = 0x3fbf31;
static const uint8_t hire_class_name_original[] = {0xe8,0xaa,0x5a,0xed,0xff};
static const unsigned hire_name_table = 0xd78dd0;
static const unsigned hire_lookup_name = 0x2d26f0;
static const struct { unsigned at; uint8_t original[5]; } hire_art_calls[] = {
    {0x3f9a49, {0xe8,0x72,0x25,0xc6,0xff}},
    {0x3fb354, {0xe8,0x67,0x0c,0xc6,0xff}},
    {0x3fb3b5, {0xe8,0x06,0x0c,0xc6,0xff}},
    {0x3fb2e6, {0xe8,0xa5,0x58,0xf3,0xff}},
    {0x3f9a55, {0xe8,0xc6,0xdc,0xe6,0xff}},
    {0x3fb3cf, {0xe8,0x4c,0xc3,0xe6,0xff}},
    {0x3f9a86, {0xe8,0x55,0x6b,0xf3,0xff}},
};
static const uint8_t hire_campaign_signature[] = {0x48,0x8d,0x05,0xb9,0x05,0xa3,0x00,0xc3};
static const struct { unsigned at; uint8_t original[11]; } hire_sites[] = {
    {0x3f6a87, {0xb8,0,1,0,0,0x81,0xc6,0x9f,0,0,0}},
    {0x3f6b0c, {0xb8,0,2,0,0,0x81,0xc6,0xa3,0,0,0}},
};
#endif

enum { HIRE_ART_CALLS = sizeof(hire_art_calls) / sizeof(hire_art_calls[0]) };

static const uint8_t *hire_table_row(unsigned global, unsigned id, size_t size) {
    const uint8_t *table;
    uint32_t count, offset, stride;
    memcpy(&table, mm_base + global, sizeof(table));
    if (!mm_readable(table, 16))
        return NULL;
    memcpy(&count, table + 4, sizeof(count));
    memcpy(&offset, table + 8, sizeof(offset));
    memcpy(&stride, table + 12, sizeof(stride));
    if (id >= count || stride < size)
        return NULL;
    const uint8_t *row = table + offset + (size_t)id * stride;
    return mm_readable(row, size) ? row : NULL;
}

static const uint8_t *hire_sheet(const uint8_t *unit) {
    uint16_t ident;
    memcpy(&ident, unit, sizeof(ident));
    return hire_table_row(hire_template_pointer, ident, 0x3e);
}

static uint8_t *hire_purchase(void *army, const uint8_t *offer, const void *name, uint8_t mode) {
    uint8_t *(*add_member)(void *, const uint8_t *, const void *, uint8_t) = (void *)(mm_base + hire_add_party_member);
    uint8_t *member = add_member(army, offer, name, mode);
    if (!member || member[HIRE_PARTY_CORE + 0x49] != HIRE_SONGSTRESS)
        return member;

    uint8_t *loadout = member + HIRE_PARTY_CORE + HIRE_SPELL_SLOTS;
    uint16_t slots[4];
    memcpy(slots, loadout, sizeof(slots));
    static const struct { uint16_t book, effect; } songs[] = {
        {1407, 257}, /* Ardent Conga */
        {1408, 258}, /* Weakening Joropo */
    };
    void *(*add_item)(void *, void *, uint16_t) = (void *)(mm_base + hire_add_item);
    for (unsigned i = 0; i < sizeof(songs) / sizeof(songs[0]); ++i) {
        unsigned empty = 4;
        unsigned slot = 0;
        for (; slot < 4 && slots[slot] != songs[i].book; ++slot)
            if (!slots[slot] && empty == 4)
                empty = slot;
        if (slot < 4 || empty == 4)
            continue;
        const uint8_t *book = hire_table_row(hire_commodity_pointer, songs[i].book - 1000, 6);
        uint16_t effect;
        if (!book || book[2] != 0x22)
            continue;
        memcpy(&effect, book + 4, sizeof(effect));
        if (effect != songs[i].effect)
            continue;

        /* Equipped spells count against the army's spellbook inventory. */
        uint8_t award[2] = {0};
        add_item(army, award, songs[i].book);
        if (award[0])
            slots[empty] = songs[i].book;
    }
    memcpy(loadout, slots, sizeof(slots));
    return member;
}

/* The stock status window compares template IDs to the first female human.
   Supply the equivalent branch value from the actual sheet's sex field. */
static unsigned hire_status_sex(const uint8_t *unit) {
    const uint8_t *sheet = hire_sheet(unit);
    return sheet && sheet[3] == 1 ? 163 : 159;
}

static unsigned hire_count_sex(const void *member, const uint8_t *shop, unsigned slot) {
    unsigned (*sex)(const void *) = (void *)(mm_base + hire_party_sex);
    const unsigned member_sex = sex(member);
    const unsigned row_sex = slot >= HIRE_BANK;
    const uint8_t *sheet = hire_sheet(shop + HIRE_UNIT_START + slot * HIRE_UNIT_STRIDE);
    /* The native comparison uses the row's sex, so translate a match against
       the recruit's actual sex to the row expected by the original code. */
    return sheet && sheet[3] < 2 && member_sex < 2 ? member_sex ^ sheet[3] ^ row_sex : member_sex;
}

/* A custom roster can put a male or female recruit on either row.
   Keep the game's localized lookup and supply the selected recruit's sex. */
static const char *hire_tooltip_class_name(const void *texts, unsigned klass, int slot, const uint8_t *shop) {
    unsigned sex = slot >= HIRE_BANK;
    if (slot >= 0 && slot < HIRE_COUNT) {
        const uint8_t *sheet = hire_sheet(shop + HIRE_UNIT_START + slot * HIRE_UNIT_STRIDE);
        if (sheet && sheet[3] < 2)
            sex = sheet[3];
    }
    const char *(*lookup)(const void *, unsigned, unsigned) = (void *)(mm_base + hire_class_name);
    return lookup(texts, klass, sex);
}

/* The offer's class picture, 255 when the class has none (the Templar classes). */
static unsigned hire_class_icon(const uint8_t *unit) {
    const uint8_t *sheet = hire_sheet(unit);
    const uint8_t *klass = hire_table_row(hire_class_pointer, unit[0x49], 0xa8);
    unsigned icon = 255;
    if (klass && sheet) {
        unsigned column = sheet[0x39]; /* Same picture column as Class Change. */
        if (column == 1)
            column = sheet[3] == 1;
        if (column < 16)
            icon = klass[0x98 + column];
        if (icon == 255)
            icon = klass[0x98 + (sheet[3] == 1)];
        for (unsigned i = 0; icon == 255 && i < 16; ++i)
            icon = klass[0x98 + i];
    }
    return icon;
}

static int hire_picture_name(char *out, const char *format, const char *prefix, const uint8_t *unit) {
    int (*native_format)(char *, const char *, ...) = (void *)(mm_base + hire_native_format);
    return native_format(out, format, prefix, hire_class_icon(unit));
}

/* The Class Change path sizes the live renderer after binding its artwork. */
static uint8_t hire_bind_and_size_picture(void *widget, const char *name) {
    uint8_t (*bind)(void *, const char *) = (void *)(mm_base + hire_bind_picture);
    const uint8_t result = bind(widget, name);
    if (result) {
        void (*size)(void *) = (void *)(mm_base + hire_size_picture);
        size(widget);
    }
    return result;
}

/* Live status picture. The stock status panel shows a class picture chosen by
   class and race, so special sprites and unique-class mismatches (a hawkman
   Vartan shows Canopus) never appear. The editor exports every sheet's standing
   pose and the battle palettes to hire-sprites.bin; here the offer's pose is
   coloured with its palette and handed to the game as an uncompressed btx
   texture, through the same holder call the picture binder uses for files.
   Offers without an exported pose keep the class picture. */
enum { HIRE_ART_HEADER = 0x50, HIRE_ART_CACHE = 96, HIRE_ART_MAX_SIDE = 512 };
static uint8_t *hire_art_file;
static size_t hire_art_size;
static unsigned hire_art_palettes, hire_art_poses;
static const uint8_t *hire_status_unit;
static struct { uint32_t key; uint8_t *btx; } hire_art_cache[HIRE_ART_CACHE];
static unsigned hire_art_cached;

static void hire_art_load(const wchar_t *config) {
    wchar_t path[32768];
    wcsncpy(path, config, 32767);
    path[32767] = 0;
    wchar_t *slash = wcsrchr(path, L'\\');
    if (!slash || (size_t)(slash + 1 - path) + 17 > 32767)
        return;
    wcscpy(slash + 1, L"hire-sprites.bin");
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (file == INVALID_HANDLE_VALUE) {
        mm_log("Shop hiring: hire-sprites.bin not found; Hire keeps the class pictures.\r\n");
        return;
    }
    LARGE_INTEGER size;
    uint8_t *data = NULL;
    DWORD read = 0;
    if (GetFileSizeEx(file, &size) && size.QuadPart >= 12 && size.QuadPart < 64 * 1024 * 1024 &&
        (data = HeapAlloc(GetProcessHeap(), 0, (size_t)size.QuadPart)) &&
        !(ReadFile(file, data, (DWORD)size.QuadPart, &read, 0) && read == (DWORD)size.QuadPart)) {
        HeapFree(GetProcessHeap(), 0, data);
        data = NULL;
    }
    CloseHandle(file);
    if (!data) {
        mm_log("Shop hiring: could not read hire-sprites.bin.\r\n");
        return;
    }
    uint32_t version;
    uint16_t palettes, poses;
    memcpy(&version, data + 4, 4);
    memcpy(&palettes, data + 8, 2);
    memcpy(&poses, data + 10, 2);
    const size_t index = 12 + (size_t)palettes * 1024, end = index + (size_t)poses * 8;
    int valid = !memcmp(data, "HSPR", 4) && version == 1 && palettes && end <= (size_t)size.QuadPart;
    for (unsigned i = 0; valid && i < poses; ++i) {
        uint32_t at;
        uint16_t w, h;
        memcpy(&at, data + index + i * 8 + 4, 4);
        if (at < end || (size_t)at + 8 > (size_t)size.QuadPart) {
            valid = 0;
            break;
        }
        memcpy(&w, data + at, 2);
        memcpy(&h, data + at + 2, 2);
        valid = w && h && w <= HIRE_ART_MAX_SIDE && h <= HIRE_ART_MAX_SIDE &&
                (size_t)at + 8 + (size_t)w * h <= (size_t)size.QuadPart;
    }
    if (!valid) {
        HeapFree(GetProcessHeap(), 0, data);
        mm_log("Shop hiring: hire-sprites.bin is invalid; Hire keeps the class pictures.\r\n");
        return;
    }
    hire_art_file = data;
    hire_art_size = (size_t)size.QuadPart;
    hire_art_palettes = palettes;
    hire_art_poses = poses;
}

static const uint8_t *hire_art_pose(unsigned actor, unsigned family) {
    const uint8_t *index = hire_art_file + 12 + (size_t)hire_art_palettes * 1024;
    for (unsigned i = 0; i < hire_art_poses; ++i, index += 8) {
        uint16_t a;
        memcpy(&a, index, 2);
        if (a == actor && index[2] == family) {
            uint32_t at;
            memcpy(&at, index + 4, 4);
            return hire_art_file + at;
        }
    }
    return NULL;
}

/* The offer's standing sprite as a btx texture, built once per sprite and palette.
   class_sprites: also draw a class's sprite for sheets that wear it when the class
   has a picture of its own. The status picture uses this so every switch between
   offers goes from one of these textures to another; a stock picture after one of
   them was briefly drawn at the previous picture's width. Only generic humans do
   this; large monsters keep their stock pictures, as does any class sprite wider
   than the stock pictures (96). */
enum { HIRE_STOCK_WIDTH = 96 };
static uint8_t *hire_art_texture(const uint8_t *unit, int class_sprites) {
    if (!hire_art_file || !unit || !mm_readable(unit, 0x50))
        return NULL;
    const uint8_t *sheet = hire_sheet(unit);
    const uint8_t *klass = hire_table_row(hire_class_pointer, unit[0x49], 0xa8);
    if (!sheet || !klass)
        return NULL;
    uint16_t actor;
    memcpy(&actor, sheet + 0x3a, 2);
    const unsigned family = sheet[0x3c];
    unsigned palette;
    int instead_of_picture = 0;
    if (actor) {
        /* The sheet's own sprite: its palette, else the class palette. */
        palette = sheet[0x3d] != 255 ? sheet[0x3d] : klass[0x94];
    } else {
        /* The sheet wears its class's sprite (+0x90 male, +0x92 female). */
        if (hire_class_icon(unit) != 255) {
            /* Only generic humans (race value 1). Large monsters' class sprites need
               a pose family the sheet doesn't give (it says 0, which crops them), so
               they keep their stock picture. */
            if (!class_sprites || sheet[0x39] != 1)
                return NULL;
            instead_of_picture = 1;
        }
        memcpy(&actor, klass + (sheet[3] == 1 ? 0x92 : 0x90), 2);
        if (!actor)
            return NULL;
        palette = klass[0x94] != 255 ? klass[0x94] : sheet[0x3d];
    }
    if (palette >= hire_art_palettes)
        palette = 0; /* 255 included: the player palette, as generics use. */
    const uint32_t key = actor | (uint32_t)family << 16 | (uint32_t)palette << 24;
    for (unsigned i = 0; i < hire_art_cached; ++i)
        if (hire_art_cache[i].key == key) {
            uint16_t cached_width;
            memcpy(&cached_width, hire_art_cache[i].btx + 8, 2);
            return instead_of_picture && cached_width > HIRE_STOCK_WIDTH ? NULL : hire_art_cache[i].btx;
        }
    const uint8_t *pose = hire_art_pose(actor, family);
    if (!pose || hire_art_cached == HIRE_ART_CACHE)
        return NULL;
    uint16_t w, h;
    memcpy(&w, pose, 2);
    memcpy(&h, pose + 2, 2);
    if (instead_of_picture && w > HIRE_STOCK_WIDTH)
        return NULL;
    const uint32_t size = (uint32_t)w * h * 4;
    uint8_t *b = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, HIRE_ART_HEADER + size);
    if (!b)
        return NULL;
    /* btx header, as in the game's own menu textures, with format 0 (R8G8B8A8). */
    const uint32_t stride = (uint32_t)w * 4, data = HIRE_ART_HEADER, tail = HIRE_ART_HEADER + size + 0x30;
    const uint32_t name_at = 0x34, one = 1, name_end = 0x4c, ff = 0xff;
    memcpy(b, "btx", 4);
    b[4] = 3;
    b[5] = 1;
    memcpy(b + 8, &w, 2);
    memcpy(b + 10, &h, 2);
    memcpy(b + 12, &stride, 4);
    b[16] = 0;
    b[19] = 1;
    b[20] = 1;
    b[21] = 5;
    memcpy(b + 24, &data, 4);
    memcpy(b + 28, &ff, 4);
    memcpy(b + 32, &tail, 4);
    memcpy(b + 36, &name_at, 4);
    memcpy(b + 40, &one, 4);
    memcpy(b + 44, &name_end, 4);
    /* The texture manager caches textures by this embedded name. */
    snprintf((char *)b + 0x34, 0x18, "hire_unit_%04x_%02x_%02x", actor, family, palette);
    const uint8_t *colours = hire_art_file + 12 + (size_t)palette * 1024;
    const uint8_t *indexes = pose + 8;
    uint8_t *p = b + data;
    for (uint32_t i = 0; i < (uint32_t)w * h; ++i, p += 4)
        if (indexes[i]) {
            memcpy(p, colours + indexes[i] * 4, 4);
            p[3] = 255;
        }
    hire_art_cache[hire_art_cached].key = key;
    hire_art_cache[hire_art_cached].btx = b;
    ++hire_art_cached;
    return b;
}

/* The status panel formats its class-picture name from the offer, then binds it. */
static int hire_status_picture_name(char *out, const char *format, const char *prefix, const uint8_t *unit) {
    hire_status_unit = unit;
    return hire_picture_name(out, format, prefix, unit);
}

static uint8_t hire_bind_sprite(uint8_t *widget, const char *name, uint8_t *btx) {
    void *renderer = btx && mm_readable(widget, 0xc8) ? *(void **)(widget + 8) : NULL;
    uint8_t *holder = renderer ? *(uint8_t **)(widget + 0xc0) : NULL;
    if (!holder || !mm_readable(holder, 0x60) || !mm_readable(renderer, 8))
        return hire_bind_and_size_picture(widget, name);
    typedef unsigned (*Kind)(void *);
    if (((Kind)(*(void ***)renderer)[0x148 / 8])(renderer) != 1)
        return hire_bind_and_size_picture(widget, name);
    typedef void (*SetData)(void *, const void *, const void *, int, const char *, int);
    ((SetData)(mm_base + hire_holder_set_data))(holder, btx, NULL, -1, (const char *)btx + 0x34, 0);
    uint8_t *texture = *(uint8_t **)(holder + 0x38);
    if (!texture)
        return 0;
    typedef void (*Attach)(void *, void *);
    ((Attach)(mm_base + hire_renderer_attach))(renderer, texture + 0xbc);
    void (*size)(void *) = (void *)(mm_base + hire_size_picture);
    size(widget);
    return 1;
}

/* An offer with neither a class picture nor any sprite (a generic sheet in a
   boss class such as Death Knight) would ask for the missing picture 255; the
   game then keeps whatever it showed last. Show nothing instead. */
static uint8_t hire_blank_btx[HIRE_ART_HEADER + 4 * 4 * 4];
static uint8_t *hire_blank(void) {
    uint8_t *b = hire_blank_btx;
    if (!b[0]) {
        const uint16_t side = 4;
        const uint32_t stride = 16, data = HIRE_ART_HEADER, tail = HIRE_ART_HEADER + 64 + 0x30;
        const uint32_t name_at = 0x34, one = 1, name_end = 0x4c, ff = 0xff;
        b[4] = 3;
        b[5] = 1;
        memcpy(b + 8, &side, 2);
        memcpy(b + 10, &side, 2);
        memcpy(b + 12, &stride, 4);
        b[19] = 1;
        b[20] = 1;
        b[21] = 5;
        memcpy(b + 24, &data, 4);
        memcpy(b + 28, &ff, 4);
        memcpy(b + 32, &tail, 4);
        memcpy(b + 36, &name_at, 4);
        memcpy(b + 40, &one, 4);
        memcpy(b + 44, &name_end, 4);
        memcpy(b + 0x34, "hire_unit_blank", 16);
        memcpy(b, "btx", 4); /* last, so a half-built header is never used */
    }
    return b;
}

/* The offer's sprite; a blank picture when it has no class picture either. */
static uint8_t *hire_offer_picture(const uint8_t *unit, int class_sprites) {
    uint8_t *btx = hire_art_texture(unit, class_sprites);
    if (!btx && unit && hire_class_icon(unit) == 255)
        btx = hire_blank();
    return btx;
}

static uint8_t hire_status_bind(uint8_t *widget, const char *name) {
    return hire_bind_sprite(widget, name, hire_offer_picture(hire_status_unit, 1));
}

/* The class list keeps its class pictures; an offer whose class has none
   (which would show a stale picture) gets its sprite instead. */
static const uint8_t *hire_list_unit;
static int hire_list_picture_name(char *out, const char *format, const char *prefix, const uint8_t *unit) {
    hire_list_unit = unit;
    return hire_picture_name(out, format, prefix, unit);
}

static uint8_t hire_list_bind(uint8_t *widget, const char *name) {
    const uint8_t *unit = hire_list_unit;
    hire_list_unit = NULL;
    const int no_picture = unit && hire_class_icon(unit) == 255;
    return hire_bind_sprite(widget, name, no_picture ? hire_offer_picture(unit, 0) : NULL);
}

/* After the upper panel refreshes, resize its widget and source rectangle.
   The resize also updates the picture's pending quad size. Binding a texture
   commits the quad *before* this resize, so its four visible vertices can
   still span the previous offer's width. Use the binder's own commit routine
   when the material and the pending size differ. */
static uint8_t *hire_status_rect(uint8_t *widget) {
    void (*size)(void *) = (void *)(mm_base + hire_size_picture);
    size(widget);
    float rect[4];
    memcpy(rect, widget + 0x28, sizeof(rect));
    if (rect[2] > 0 && rect[2] < 4096 && rect[3] > 0 && rect[3] < 4096) {
        const uint16_t uv[4] = {0, 0, (uint16_t)(rect[2] + 0.5f), (uint16_t)(rect[3] + 0.5f)};
        memcpy(widget + 0xd0, uv, sizeof(uv));
        uint8_t *renderer = *(uint8_t **)(widget + 8);
        if (renderer) {
            uint8_t *picture = *(uint8_t **)(renderer + 0x390);
            uint8_t *material = *(uint8_t **)(picture + 0x270);
            if (material && memcmp(picture + 0x278, material + 0x54, 2 * sizeof(float))) {
                void (*commit)(void *, void *) = (void *)(mm_base + hire_sync_picture);
                commit(picture, material);
            }
        }
    }
    return widget + 0x28;
}

/* Draw from the campaign's saved Battles counter without touching game RNG. */
static uint32_t hire_random(uint32_t *seed) {
    uint32_t value = (*seed += 0x9e3779b9u);
    value = (value ^ (value >> 16)) * 0x21f0aaadu;
    value = (value ^ (value >> 15)) * 0x735a2d97u;
    return value ^ (value >> 15);
}

static void hire_refresh_roster(uint32_t battles, int entering) {
    const int same_battle = hire_rotation_synced &&
        (battles == hire_last_battle || (!hire_rotate_after_battle && !hire_rotate_on_open));
    if (same_battle && !(hire_rotate_on_open && entering))
        return;
    const uint32_t visit = same_battle ? hire_visit + 1 : 0;
    uint32_t seed = battles ^ (visit * 0x9e3779b9u);
    uint32_t classes[HIRE_COUNT];
    uint16_t templates[HIRE_COUNT];
    uint32_t names[HIRE_COUNT];
    unsigned choices[HIRE_COUNT];
    uint8_t taken[HIRE_MAX_CHOICES] = {0};
    const unsigned banks = hire_whole_pool ? 1 : 2;
    const unsigned draws = HIRE_COUNT / banks;
    for (unsigned bank = 0; bank < banks; ++bank) {
        unsigned pool[HIRE_MAX_CHOICES], remaining = 0;
        for (unsigned choice = 0; choice < hire_choice_count; ++choice)
            if (!taken[choice] && (hire_whole_pool || hire_choices[choice].bank == bank || hire_choices[choice].bank == HIRE_MONSTER_BANK))
                pool[remaining++] = choice;
        for (unsigned i = 0; i < draws; ++i) {
            const unsigned draw = hire_random(&seed) % remaining;
            const unsigned chosen = pool[draw];
            pool[draw] = pool[--remaining];
            taken[chosen] = 1;
            const unsigned slot = bank * draws + i;
            choices[slot] = chosen;
            classes[slot] = hire_choices[chosen].klass;
            templates[slot] = hire_choices[chosen].sheets[hire_random(&seed) % HIRE_POOL];
            names[slot] = hire_choices[chosen].bank == 1 ? 0x200 : 0x100;
        }
    }
    if (!mm_write(mm_base + hire_class_table, classes, sizeof(classes))) {
        mm_log("Shop hiring: could not refresh the roster.\r\n");
        return;
    }
    for (unsigned slot = 0; slot < HIRE_COUNT; ++slot)
        for (unsigned draw = 0; draw < HIRE_POOL; ++draw)
            hire_templates[slot][draw] = templates[slot];
    memcpy(hire_name_banks, names, sizeof(names));
    memcpy(hire_active_choices, choices, sizeof(choices));
    hire_last_battle = battles;
    hire_visit = visit;
    hire_rotation_synced = 1;
}

static void hire_set_identity(void *shop, unsigned slot) {
    const unsigned choice = hire_active_choices[slot];
    const char *name = hire_choices[choice].name;
    const unsigned name_id = hire_choices[choice].name_id;
    if (name_id) {
        const uint8_t *root = mm_base + hire_name_table;
        /* Same localized name table the game's named-unit display uses. */
        if (!hire_table_row(hire_name_table + 0x148, name_id, sizeof(uint64_t)))
            return;
        const char *(*lookup)(const void *, unsigned) = (void *)(mm_base + hire_lookup_name);
        name = lookup(root, name_id);
    }
    if (!name || !name[0])
        return;
    uint8_t *unit = (uint8_t *)shop + HIRE_UNIT_START + slot * HIRE_UNIT_STRIDE;
    unit[0x4e] = (unit[0x4e] & 0xf8) | hire_choices[choice].clan;
    uint8_t *entry = (uint8_t *)shop + HIRE_NAME_START + slot * HIRE_NAME_STRIDE;
    /* Zero the ID and language tag so the game keeps the literal UTF-8 name
       when it displays the offer, opens name entry or copies it into the army. */
    memset(entry, 0, HIRE_NAME_STRIDE);
    size_t length = 0;
    while (length < HIRE_NAME_BYTES && name[length])
        ++length;
    while (length && ((unsigned char)name[length] & 0xc0) == 0x80)
        --length; /* Keep a complete UTF-8 character at the end. */
    memcpy(entry, name, length);
#ifdef SHOP_HIRING_STEAM
    memcpy(entry + HIRE_COUNT * HIRE_NAME_STRIDE, entry, HIRE_NAME_STRIDE);
#endif
}

static void hire_generate(void *shop, int entering) {
    if (hire_rotation_enabled) {
        const uint8_t *(*campaign)(void) = (void *)(mm_base + hire_campaign);
        uint32_t battles;
        /* This is the first u32 in the Warren Report statistics block. */
        memcpy(&battles, campaign() + 0x319c, sizeof(battles));
        hire_refresh_roster(battles, entering);
    }
    ((void (*)(void *))(mm_base + hire_generator))(shop);
    for (unsigned slot = 0; slot < HIRE_COUNT; ++slot)
        hire_set_identity(shop, slot);
    if (entering) {
        /* Widget initialization already runs this pass. The separate Hire
           command regenerates the offers without recalculating their face
           IDs or registering the new art before opening the list. */
        void (*prepare)(void *) = (void *)(mm_base + hire_prepare_appearance);
        uint8_t *unit = (uint8_t *)shop + HIRE_UNIT_START;
        for (unsigned i = 0; i < HIRE_COUNT; ++i, unit += HIRE_UNIT_STRIDE)
            prepare(unit);
    }
}

static unsigned hire_hex_digit(wchar_t digit) {
    if (digit >= L'0' && digit <= L'9') return (unsigned)(digit - L'0');
    if (digit >= L'a' && digit <= L'f') return (unsigned)(digit - L'a') + 10;
    if (digit >= L'A' && digit <= L'F') return (unsigned)(digit - L'A') + 10;
    return 16;
}

static int hire_read_identity(const wchar_t *section, const wchar_t *config, unsigned choice) {
    wchar_t key[32], encoded[HIRE_NAME_BYTES * 2 + 2];
    char *name = hire_choices[choice].name;
    name[0] = 0;
    swprintf(key, sizeof(key) / sizeof(key[0]), L"NameId%u", choice + 1);
    const unsigned name_id = GetPrivateProfileIntW(section, key, 0, config);
    if (name_id > UINT16_MAX) return 0;
    hire_choices[choice].name_id = (uint16_t)name_id;
    swprintf(key, sizeof(key) / sizeof(key[0]), L"Name%u", choice + 1);
    const DWORD size = GetPrivateProfileStringW(section, key, L"", encoded, sizeof(encoded) / sizeof(encoded[0]), config);
    if (!size && !name_id) return 1;
    if ((name_id && size) || size > HIRE_NAME_BYTES * 2 || size % 2) return 0;
    for (unsigned i = 0; i < size; i += 2) {
        const unsigned high = hire_hex_digit(encoded[i]), low = hire_hex_digit(encoded[i + 1]);
        const unsigned byte = (high << 4) | low;
        if (high > 15 || low > 15 || byte < 32 || byte == 127) return 0;
        name[i / 2] = (char)byte;
    }
    name[size / 2] = 0;
    if (size && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, (int)(size / 2), NULL, 0))
        return 0;
    swprintf(key, sizeof(key) / sizeof(key[0]), L"Clan%u", choice + 1);
    const unsigned clan = GetPrivateProfileIntW(section,key,8,config);
    if (clan > 7) return 0;
    hire_choices[choice].clan = (uint8_t)clan;
    return 1;
}

static void hire_make_call(uint8_t patch[5], unsigned site, uint8_t *relay) {
    const int32_t delta = (int32_t)((intptr_t)relay - (intptr_t)(mm_base + site + 5));
    patch[0] = 0xe8;
    memcpy(patch + 1, &delta, sizeof(delta));
}

static void hire_template_relay(uint8_t *relay, void *resume) {
#ifdef SHOP_HIRING_STEAM
    static const uint8_t index[] = {
        0x8b,0x44,0x24,0x28,  /* mov eax, [rsp+0x28] (hire slot) */
        0x41,0x8d,0x04,0x86,  /* lea eax, [r14+rax*4] */
        0x49,0xbe,            /* mov r14, template table address */
    };
    static const uint8_t load[] = {0x45,0x0f,0xb7,0x34,0x46}; /* movzx r14d, word [r14+rax*2] */
    static const uint8_t name_index[] = {0x8b,0x44,0x24,0x28,0x41,0x53,0x49,0xbb};
    static const uint8_t name_load[] = {0x41,0x8b,0x04,0x83,0x41,0x5b}; /* mov eax,[r11+rax*4]; pop r11 */
#else
    static const uint8_t index[] = {
        0x42,0x8d,0x04,0xa6,  /* lea eax, [rsi+r12*4] (random index and hire slot) */
        0x48,0xbe,            /* mov rsi, template table address */
    };
    static const uint8_t load[] = {0x0f,0xb7,0x34,0x46}; /* movzx esi, word [rsi+rax*2] */
    static const uint8_t name_index[] = {0x48,0xb8}; /* mov rax, name bank table */
    static const uint8_t name_load[] = {0x42,0x8b,0x04,0xa0}; /* mov eax,[rax+r12*4] */
#endif
    const void *table = hire_templates;
    const void *names = hire_name_banks;
    memcpy(relay, index, sizeof(index));
    relay += sizeof(index);
    memcpy(relay, &table, sizeof(table));
    relay += sizeof(table);
    memcpy(relay, load, sizeof(load));
    relay += sizeof(load);
    /* Use the offer's name bank, including monsters drawn into either half. */
    memcpy(relay, name_index, sizeof(name_index));
    relay += sizeof(name_index);
    memcpy(relay, &names, sizeof(names));
    relay += sizeof(names);
    memcpy(relay, name_load, sizeof(name_load));
    relay += sizeof(name_load);
    mm_abs_jump(relay, resume);
}

static void mm_install_shop_hiring(const wchar_t *config) {
    static const wchar_t section[] = L"ShopHiring";
    if (!GetPrivateProfileIntW(section, L"Enabled", 0, config))
        return;
    hire_rotate_on_open = GetPrivateProfileIntW(section, L"RotateOnOpen", 0, config) != 0;
    hire_rotate_after_battle = GetPrivateProfileIntW(section, L"RotateAfterBattle", 0, config) != 0;
    hire_whole_pool = GetPrivateProfileIntW(section, L"WholePool", 0, config) != 0;
    hire_rotation_enabled = hire_whole_pool || hire_rotate_after_battle || hire_rotate_on_open || GetPrivateProfileIntW(section, L"UsePool", 0, config) != 0;
    hire_choice_count = hire_rotation_enabled ? GetPrivateProfileIntW(section, L"ChoiceCount", HIRE_COUNT, config) : HIRE_COUNT;
    if (hire_choice_count < HIRE_COUNT || hire_choice_count > HIRE_MAX_CHOICES) {
        mm_log("Shop hiring: invalid number of choices.\r\n");
        return;
    }
    uint32_t classes[HIRE_COUNT];
    unsigned bank_count[3] = {0};
    for (unsigned i = 0; i < hire_choice_count; ++i) {
        wchar_t key[32];
        swprintf(key, sizeof(key) / sizeof(key[0]), L"Class%u", i + 1);
        const unsigned klass = GetPrivateProfileIntW(section, key, 0, config);
        if (!klass || klass > 255) {
            mm_log("Shop hiring: invalid class in roster.\r\n");
            return;
        }
        hire_choices[i].klass = klass;
        swprintf(key, sizeof(key) / sizeof(key[0]), L"Bank%u", i + 1);
        const unsigned bank = GetPrivateProfileIntW(section, key, i < HIRE_COUNT ? 1 + (i >= HIRE_BANK) : 0, config);
        if (bank < 1 || bank > 3) {
            mm_log("Shop hiring: invalid name bank in roster.\r\n");
            return;
        }
        hire_choices[i].bank = bank - 1;
        ++bank_count[bank - 1];
        if (i < HIRE_COUNT) {
            classes[i] = klass;
            hire_name_banks[i] = bank == 2 ? 0x200 : 0x100;
            hire_active_choices[i] = i;
        }
        for (unsigned j = 0; j < HIRE_POOL; ++j) {
            swprintf(key, sizeof(key) / sizeof(key[0]), L"Template%u_%u", i + 1, j + 1);
            unsigned sheet = GetPrivateProfileIntW(section, key, 0, config);
            if (!sheet || sheet > UINT16_MAX) {
                mm_log("Shop hiring: invalid character sheet in roster.\r\n");
                return;
            }
            hire_choices[i].sheets[j] = (uint16_t)sheet;
            if (i < HIRE_COUNT)
                hire_templates[i][j] = (uint16_t)sheet;
        }
        if (!hire_read_identity(section, config, i)) {
            mm_log("Shop hiring: invalid fixed name or clan.\r\n");
            return;
        }
    }
    if (hire_rotation_enabled && !hire_whole_pool && bank_count[HIRE_MONSTER_BANK] < HIRE_COUNT &&
        (bank_count[0] < HIRE_BANK || bank_count[1] < HIRE_BANK)) {
        mm_log("Shop hiring: not enough choices per name bank.\r\n");
        return;
    }
    static const uint32_t original_classes[] = {1,2,3,4,5,1,2,3,4,5};
    if (memcmp(mm_base + hire_class_table, original_classes, sizeof(original_classes))) {
        mm_log("Shop hiring: native class list differs.\r\n");
        return;
    }
    for (unsigned i = 0; i < 2; ++i) {
        if (memcmp(mm_base + hire_sites[i].at, hire_sites[i].original, sizeof(hire_sites[i].original))) {
            mm_log("Shop hiring: native character selection differs.\r\n");
            return;
        }
        if (memcmp(mm_base + hire_generation_calls[i].at, hire_generation_calls[i].original, 5)) {
            mm_log("Shop hiring: menu entry fingerprint differs.\r\n");
            return;
        }
    }
    for (unsigned i = 0; i < HIRE_ART_CALLS; ++i) {
        if (memcmp(mm_base + hire_art_calls[i].at, hire_art_calls[i].original, 5)) {
            mm_log("Shop hiring: preview fingerprint differs.\r\n");
            return;
        }
    }
    if (memcmp(mm_base + hire_purchase_call, hire_purchase_original, sizeof(hire_purchase_original))) {
        mm_log("Shop hiring: purchase fingerprint differs.\r\n");
        return;
    }
    if (memcmp(mm_base + hire_class_name_call, hire_class_name_original, sizeof(hire_class_name_original))) {
        mm_log("Shop hiring: class tooltip fingerprint differs.\r\n");
        return;
    }
    uint8_t commit_call[5];
    hire_make_call(commit_call, hire_sync_call, mm_base + hire_sync_picture);
    if (memcmp(mm_base + hire_status_rect_call, hire_status_rect_original, sizeof(hire_status_rect_original)) ||
        memcmp(mm_base + hire_sync_call, commit_call, sizeof(commit_call))) {
        mm_log("Shop hiring: status picture fingerprint differs.\r\n");
        return;
    }
    static const uint8_t size_signature[] = {0x48,0x89,0x5c,0x24,0x18,0x57,0x48,0x83,0xec,0x20};
    if (memcmp(mm_base + hire_size_picture, size_signature, sizeof(size_signature))) {
        mm_log("Shop hiring: picture resizing fingerprint differs.\r\n");
        return;
    }
    if (hire_rotation_enabled) {
        if (memcmp(mm_base + hire_campaign, hire_campaign_signature, sizeof(hire_campaign_signature))) {
            mm_log("Shop hiring: roster rotation fingerprint differs.\r\n");
            return;
        }
        hire_rotation_synced = 0;
    }
    static const uint8_t prepare_signature[] = {0x48,0x85,0xc9,0x74,0x1c,0x53,0x48,0x83,0xec,0x20};
    if (memcmp(mm_base + hire_prepare_appearance, prepare_signature, sizeof(prepare_signature))) {
        mm_log("Shop hiring: appearance preparation fingerprint differs.\r\n");
        return;
    }
    uint8_t *relay = mm_near_page();
    if (!relay) {
        mm_log("Shop hiring: could not allocate the template relays.\r\n");
        return;
    }
    uint8_t patches[2][sizeof(hire_sites[0].original)];
    for (unsigned i = 0; i < 2; ++i) {
        uint8_t *entry = relay + 64 * i, *site = mm_base + hire_sites[i].at;
        hire_template_relay(entry, site + sizeof(hire_sites[i].original));
        memset(patches[i], 0x90, sizeof(patches[i]));
        patches[i][0] = 0xe9;
        const int32_t delta = (int32_t)((intptr_t)entry - (intptr_t)(site + 5));
        memcpy(patches[i] + 1, &delta, sizeof(delta));
    }
    uint8_t calls[2][5], art[HIRE_ART_CALLS][5];
    for (unsigned i = 0; i < 2; ++i) {
        uint8_t *entry = relay + 128 + 32 * i;
        entry[0] = 0xba; /* mov edx, entering: only the Employ sequence starts a visit */
        memcpy(entry + 1, &i, 4);
        mm_abs_jump(entry + 5, (void *)hire_generate);
        hire_make_call(calls[i], hire_generation_calls[i].at, entry);
    }
    static const uint8_t list_unit[] = {
        0x45,0x69,0xcf,0xb8,0x01,0,0,      /* imul r9d, r15d, 0x1b8 */
        0x4e,0x8d,0x8c,0x0f,0x60,0x02,0,0 /* lea r9, [rdi+r9+0x260] */
    };
    static const uint8_t status_unit[] = {0x4d,0x89,0xe9}; /* mov r9, r13 */
    memcpy(relay + 192, list_unit, sizeof(list_unit));
    mm_abs_jump(relay + 192 + sizeof(list_unit), (void *)hire_list_picture_name);
    memcpy(relay + 224, status_unit, sizeof(status_unit));
    mm_abs_jump(relay + 224 + sizeof(status_unit), (void *)hire_status_picture_name);
    mm_abs_jump(relay + 256, (void *)hire_status_sex);
    hire_make_call(art[0], hire_art_calls[0].at, relay + 192);
    hire_make_call(art[1], hire_art_calls[1].at, relay + 224);
    hire_make_call(art[2], hire_art_calls[2].at, relay + 224);
    hire_make_call(art[3], hire_art_calls[3].at, relay + 256);
    mm_abs_jump(relay + 288, (void *)hire_list_bind);
    hire_make_call(art[4], hire_art_calls[4].at, relay + 288);
    mm_abs_jump(relay + 384, (void *)hire_status_bind);
    hire_make_call(art[5], hire_art_calls[5].at, relay + 384);
    static const uint8_t count_args[] = {0x48,0x89,0xfa,0x45,0x89,0xf8}; /* mov rdx,rdi; mov r8d,r15d */
    memcpy(relay + 320, count_args, sizeof(count_args));
    mm_abs_jump(relay + 320 + sizeof(count_args), (void *)hire_count_sex);
    hire_make_call(art[6], hire_art_calls[6].at, relay + 320);
    uint8_t purchase[5];
    mm_abs_jump(relay + 352, (void *)hire_purchase);
    hire_make_call(purchase, hire_purchase_call, relay + 352);
    uint8_t status_rect[5];
    mm_abs_jump(relay + 416, (void *)hire_status_rect);
    hire_make_call(status_rect, hire_status_rect_call, relay + 416);
    uint8_t class_name[5];
    /* mov r8d, edi (selected slot); mov r9, rbp (shop object) */
    static const uint8_t tooltip_args[] = {0x41,0x89,0xf8,0x49,0x89,0xe9};
    memcpy(relay + 448, tooltip_args, sizeof(tooltip_args));
    mm_abs_jump(relay + 448 + sizeof(tooltip_args), (void *)hire_tooltip_class_name);
    hire_make_call(class_name, hire_class_name_call, relay + 448);
    FlushInstructionCache(GetCurrentProcess(), relay, 480);
    if (!mm_write(mm_base + hire_class_table, classes, sizeof(classes)) ||
        !mm_write(mm_base + hire_sites[0].at, patches[0], sizeof(patches[0])) ||
        !mm_write(mm_base + hire_sites[1].at, patches[1], sizeof(patches[1])) ||
        !mm_write(mm_base + hire_generation_calls[0].at, calls[0], sizeof(calls[0])) ||
        !mm_write(mm_base + hire_generation_calls[1].at, calls[1], sizeof(calls[1])) ||
        !mm_write(mm_base + hire_art_calls[0].at, art[0], sizeof(art[0])) ||
        !mm_write(mm_base + hire_art_calls[1].at, art[1], sizeof(art[1])) ||
        !mm_write(mm_base + hire_art_calls[2].at, art[2], sizeof(art[2])) ||
        !mm_write(mm_base + hire_art_calls[3].at, art[3], sizeof(art[3])) ||
        !mm_write(mm_base + hire_art_calls[4].at, art[4], sizeof(art[4])) ||
        !mm_write(mm_base + hire_art_calls[5].at, art[5], sizeof(art[5])) ||
        !mm_write(mm_base + hire_art_calls[6].at, art[6], sizeof(art[6])) ||
        !mm_write(mm_base + hire_purchase_call, purchase, sizeof(purchase)) ||
        !mm_write(mm_base + hire_status_rect_call, status_rect, sizeof(status_rect)) ||
        !mm_write(mm_base + hire_class_name_call, class_name, sizeof(class_name))) {
        mm_write(mm_base + hire_class_table, original_classes, sizeof(original_classes));
        for (unsigned i = 0; i < 2; ++i)
            mm_write(mm_base + hire_sites[i].at, hire_sites[i].original, sizeof(hire_sites[i].original));
        for (unsigned i = 0; i < 2; ++i)
            mm_write(mm_base + hire_generation_calls[i].at, hire_generation_calls[i].original, sizeof(calls[i]));
        for (unsigned i = 0; i < HIRE_ART_CALLS; ++i)
            mm_write(mm_base + hire_art_calls[i].at, hire_art_calls[i].original, sizeof(art[i]));
        mm_write(mm_base + hire_purchase_call, hire_purchase_original, sizeof(hire_purchase_original));
        mm_write(mm_base + hire_status_rect_call, hire_status_rect_original, sizeof(hire_status_rect_original));
        mm_write(mm_base + hire_class_name_call, hire_class_name_original, sizeof(hire_class_name_original));
        mm_log("Shop hiring: could not install the roster.\r\n");
        return;
    }
    mm_log(hire_rotate_on_open ? "Shop hiring: visit rotation enabled.\r\n" :
           hire_rotate_after_battle ? "Shop hiring: battle-based rotation enabled.\r\n" :
           hire_rotation_enabled ? "Shop hiring: hiring pool enabled.\r\n" : "Shop hiring: custom roster enabled.\r\n");
    hire_art_load(config);
    if (hire_art_file) {
        char line[96];
        snprintf(line, sizeof(line), "Shop hiring: status picture draws each offer's own sprite (%u poses).\r\n", hire_art_poses);
        mm_log(line);
    }
}
