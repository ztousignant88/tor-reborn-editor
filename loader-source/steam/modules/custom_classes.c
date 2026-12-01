/* Always-available classes: classes a project created ("New class from this one") are
 * listed in Change Class without the player first unlocking them.
 *
 * The Change Class menu asks one native routine per class whether it can be shown
 * (only the menu calls it). That routine reads the player's per-class unlock entry,
 * a qword at availability+class*16, and hides the class while the bits it checks are
 * zero. A class the game has never heard of is never unlocked, so it never shows.
 *
 * This module wraps that one call. For a listed class it hands the routine a copy of
 * the unlock table with that class's entry marked unlocked (bit 0 for the low mask,
 * bit 16 for the high mask that class +0x58 selects), then calls whatever the call
 * pointed at before: the native routine, or Special Class Change's wrapper. Race
 * permissions, Height/Size and the class mark are still checked as usual. Nothing is
 * written to the real unlock table or to the save.
 *
 * Configuration (menu-mods.ini):
 *   [CustomClasses]
 *   Classes=23,24      native class numbers 1..79
 */
#ifndef MCC_CALL_SITE
#define MCC_CALL_SITE 0x521a4cu  /* Steam 1.0.8: call <availability> in the class menu loop */
#endif
#define MCC_CLASSES 80u          /* the unlock table and the native menu stop at 80 */
#define MCC_UNLOCKED 0x10001ull

typedef int (*MccEligibility)(const void *availability, int class_id, const void *unit);
static MccEligibility mcc_next;
static unsigned char mcc_listed[MCC_CLASSES];
static unsigned char mcc_table[MCC_CLASSES * 16];
static int mcc_installed;

static int mcc_eligibility(const void *availability, int class_id, const void *unit)
{
    if (class_id > 0 && (unsigned)class_id < MCC_CLASSES && mcc_listed[class_id]
        && mm_readable(availability, sizeof(mcc_table))) {
        uint64_t entry;
        memcpy(mcc_table, availability, sizeof(mcc_table));
        memcpy(&entry, mcc_table + (size_t)class_id * 16, 8);
        entry |= MCC_UNLOCKED;
        memcpy(mcc_table + (size_t)class_id * 16, &entry, 8);
        return mcc_next(mcc_table, class_id, unit);
    }
    return mcc_next(availability, class_id, unit);
}

static unsigned mcc_parse(const wchar_t *text)
{
    unsigned count = 0;
    memset(mcc_listed, 0, sizeof(mcc_listed));
    for (const wchar_t *p = text; *p;) {
        while (*p == L',' || *p == L' ') p++;
        if (!*p) break;
        unsigned value = 0, digits = 0;
        while (*p >= L'0' && *p <= L'9' && digits < 4) value = value * 10 + (unsigned)(*p++ - L'0'), digits++;
        if (!digits || (*p && *p != L',' && *p != L' ')) return 0;   /* reject the whole list */
        if (value == 0 || value >= MCC_CLASSES) return 0;
        if (!mcc_listed[value]) mcc_listed[value] = 1, count++;
    }
    return count;
}

static int mm_install_custom_classes(const wchar_t *config)
{
    if (mcc_installed) return 1;
    wchar_t text[512];
    GetPrivateProfileStringW(L"CustomClasses", L"Classes", L"", text, 512, config);
    if (!text[0]) return 0;
    unsigned count = mcc_parse(text);
    if (!count) { mm_log("Custom classes: invalid class list; not installed.\r\n"); return 0; }

    unsigned char *site = mm_base + MCC_CALL_SITE, before[5];
    if (!mm_readable(site, 5)) return 0;
    memcpy(before, site, 5);
    if (before[0] != 0xe8) { mm_log("Custom classes: class menu call not found; not installed.\r\n"); return 0; }
    int32_t rel;
    memcpy(&rel, before + 1, 4);
    mcc_next = (MccEligibility)(void *)(site + 5 + rel);   /* native routine, or Special Class Change */

    unsigned char *relay = mm_near_page();
    if (!relay) return 0;
    intptr_t distance = relay - (site + 5);
    if (distance < INT32_MIN || distance > INT32_MAX) { VirtualFree(relay, 0, MEM_RELEASE); return 0; }
    mm_abs_jump(relay, (void *)mcc_eligibility);
    FlushInstructionCache(GetCurrentProcess(), relay, 14);
    unsigned char patch[5] = {0xe8};
    int32_t delta = (int32_t)distance;
    memcpy(patch + 1, &delta, 4);
    if (!mm_write(site, patch, 5)) {
        mm_write(site, before, 5);
        VirtualFree(relay, 0, MEM_RELEASE);
        mm_log("Custom classes: could not patch the class menu; not installed.\r\n");
        return 0;
    }
    mcc_installed = 1;
    char line[96];
    snprintf(line, sizeof(line), "Custom classes: %u class(es) always available in Change Class.\r\n", count);
    mm_log(line);
    return 1;
}
