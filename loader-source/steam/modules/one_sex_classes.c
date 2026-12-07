/* One-sex classes: a class whose class-list picture is "None" (255) for a unit's
 * race and sex is left out of that unit's Change Class list.
 *
 * The native availability routine (0x2c8140, called only by the Change Class menu)
 * checks the class-set mask and the unlock table, then picks the class-list
 * picture: human female +0x99, human male and story characters +0x98, other races
 * +0x98+race. A picture of 255 comes back as picture 0, the placeholder, so the
 * class still shows. Stock data never has 255 on a class a unit may use, which
 * leaves 255 free to mean "not for this race/sex".
 *
 * This module wraps the one menu call, like Custom Classes: it calls whatever the
 * call pointed at before (the native routine, Special Class Change or Custom
 * Classes) and, when that offers the class, returns -1 if the picture byte the
 * native routine would read is 255. Nothing else changes.
 *
 * Configuration (menu-mods.ini):
 *   [OneSexClasses]
 *   Enabled=1
 */
#define MOS_CALL_SITE 0x521a4cu      /* Steam 1.0.8: call <availability> in the class menu loop */
#define MOS_CLASS_TABLE 0xd68338u    /* global: class table (battle data entry 14) */
#define MOS_DEFINITIONS 0xd68290u    /* definition manager for the template getter */
#define MOS_TEMPLATE_GET 0x2d47a0u   /* (definitions, template id) -> 84-byte template row */
#define MOS_UNIT_SEX 0x333440u       /* (unit) -> 1 for female */

typedef int (*MosEligibility)(const void *availability, int class_id, const void *unit);
static MosEligibility mos_next;
static int mos_installed;

static const unsigned char *mos_class_row(int class_id)
{
    const unsigned char *table = *(const unsigned char *const *)(mm_base + MOS_CLASS_TABLE);
    if (!table || !mm_readable(table, 16)) return NULL;
    uint32_t count = *(const uint32_t *)(table + 4);
    int32_t header = *(const int32_t *)(table + 8);
    uint32_t size = *(const uint32_t *)(table + 12);
    if (class_id < 0 || (uint32_t)class_id >= count || size < 0xa8) return NULL;
    const unsigned char *row = table + header + (size_t)class_id * size;
    return mm_readable(row, 0xa8) ? row : NULL;
}

static int mos_eligibility(const void *availability, int class_id, const void *unit)
{
    int result = mos_next(availability, class_id, unit);
    if (result < 0 || !unit || !mm_readable(unit, 2)) return result;
    const unsigned char *row = mos_class_row(class_id);
    if (!row) return result;
    const unsigned char *(*get_template)(const void *, uint16_t) =
        (const unsigned char *(*)(const void *, uint16_t))(void *)(mm_base + MOS_TEMPLATE_GET);
    const unsigned char *tpl = get_template(mm_base + MOS_DEFINITIONS, *(const uint16_t *)unit);
    if (!tpl || !mm_readable(tpl, 0x3a)) return result;
    unsigned set = tpl[0x38], race = tpl[0x39], column = 0x98;
    if (set < 16 && race == 1) {
        unsigned (*sex)(const void *) = (unsigned (*)(const void *))(void *)(mm_base + MOS_UNIT_SEX);
        if (sex(unit) == 1) column = 0x99;
    } else if (set < 16 && race > 1 && race < 13) {
        column = 0x98 + race;
    }
    return row[column] == 0xff ? -1 : result;
}

static int mm_install_one_sex_classes(const wchar_t *config)
{
    if (mos_installed) return 1;
    if (!GetPrivateProfileIntW(L"OneSexClasses", L"Enabled", 0, config)) return 0;
    unsigned char *site = mm_base + MOS_CALL_SITE, before[5];
    static const unsigned char template_call[] = {0xe8, 0x1a, 0xc6, 0x00, 0x00};  /* 0x2c8181 -> 0x2d47a0 */
    if (!mm_readable(site, 5) || !mm_readable(mm_base + 0x2c8181, 5) ||
        memcmp(mm_base + 0x2c8181, template_call, sizeof template_call)) {
        mm_log("One-sex classes: unsupported game version; not installed.\r\n");
        return 0;
    }
    memcpy(before, site, 5);
    if (before[0] != 0xe8) { mm_log("One-sex classes: class menu call not found; not installed.\r\n"); return 0; }
    int32_t rel;
    memcpy(&rel, before + 1, 4);
    mos_next = (MosEligibility)(void *)(site + 5 + rel);   /* native routine or another wrapper */

    unsigned char *relay = mm_near_page();
    if (!relay) return 0;
    intptr_t distance = relay - (site + 5);
    if (distance < INT32_MIN || distance > INT32_MAX) { VirtualFree(relay, 0, MEM_RELEASE); return 0; }
    mm_abs_jump(relay, (void *)mos_eligibility);
    FlushInstructionCache(GetCurrentProcess(), relay, 14);
    unsigned char patch[5] = {0xe8};
    int32_t delta = (int32_t)distance;
    memcpy(patch + 1, &delta, 4);
    if (!mm_write(site, patch, 5)) {
        mm_write(site, before, 5);
        VirtualFree(relay, 0, MEM_RELEASE);
        mm_log("One-sex classes: could not patch the class menu; not installed.\r\n");
        return 0;
    }
    mos_installed = 1;
    mm_log("One-sex classes: a class with no picture for a unit's race and sex is hidden from it.\r\n");
    return 1;
}
