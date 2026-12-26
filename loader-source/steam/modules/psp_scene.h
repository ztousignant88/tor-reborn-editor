/* Steam 1.0.8.0. Cutscene and gesture animations (a turned head, a man on a
 * chair, a door) do not come from the body cache. Each has a sheet of its own,
 * loaded into one of the game's animation slots, so the body filter never
 * sees them. This is the same filter for those sheets.
 *
 * The game copies the pixels and the mask while it loads a sheet and keeps
 * only palette pointers into the buffer. Those are pointed back at the game's
 * own sheet right after the load, so nothing refers to our copy afterwards.
 *
 * The PSP copy is made at load time even while Reborn sheets are shown:
 * F5 then only swaps two finished sheets, also for an animation on screen. */
typedef struct {
    unsigned char input[32], output[32];
    uint32_t size;
    unsigned short cell, cells;
    short actor;                /* body whose style is used; -1 = object */
    const char *name;
} PsaSheet;
static const PfCell psa_cells[] = {
#include <psp_scene_cells.h>
};
static const PsaSheet psa_known[] = {
#include <psp_scene_catalog.h>
};
enum { PSA_COUNT=ARRAYSIZE(psa_known), PSA_RECORDS=128,
       PSA_MAX=2*1024*1024, PSA_CACHE=32*1024*1024 };

typedef struct { uint8_t *data; unsigned users, used; int refused; } PsaCopy;
typedef struct { const uint8_t *tex, *picture; int index, psp; } PsaRecord;
static PsaCopy psa_copy[PSA_COUNT];
static PsaRecord psa_record[PSA_RECORDS];
static unsigned psa_clock, psa_next;
static size_t psa_bytes;
static SRWLOCK psa_lock=SRWLOCK_INIT;      /* never held across a game call */
static volatile LONG psa_ready;

typedef void (*PsaLoad)(void *tex,const uint8_t *picture,const void *other,
                        int index,const char *name,int flags);
typedef uintptr_t (*PsaBind)(void *tex,void *commands);
static PsaLoad psa_load_native;
static PsaBind psa_bind_native;

static int psa_wants_psp(void) {
    return !(InterlockedCompareExchange(&psl_epoch,0,0)&1);
}

static int psa_identify(const uint8_t *picture) {
    if (!mm_readable(picture,32) || memcmp(picture,"pakd",4) || mpg_u32(picture+4)!=3) return -1;
    unsigned size=mpg_u32(picture+20);
    int i=0;
    while (i<PSA_COUNT && psa_known[i].size!=size) ++i;
    unsigned char digest[32];
    if (i==PSA_COUNT || !mm_readable(picture,size) || !mpg_sha256(picture,size,digest)) return -1;
    for (;i<PSA_COUNT;++i)
        if (psa_known[i].size==size && !memcmp(psa_known[i].input,digest,32)) return i;
    return -1;
}

/* The game shares masks by name. The two versions have different outlines,
 * so the copy needs a name of its own. The names stay unique this way. */
static int psa_rename_mask(uint8_t *data,unsigned size) {
    unsigned at=mpg_u32(data+16);
    if (at>size-64) return 0;
    uint8_t *mask=data+at;
    if (memcmp(mask,"btx\0",4) || mpg_u32(mask+36)!=52 || mpg_u32(mask+24)<64) return 0;
    mask[52]='~';
    return 1;
}

static uint8_t *psa_build(int i,const uint8_t *picture) {
    const PsaSheet *sheet=&psa_known[i];
    LARGE_INTEGER start,end,freq;
    QueryPerformanceCounter(&start);
    uint8_t *data=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,(SIZE_T)sheet->size+16);
    if (!data) return NULL;
    memcpy(data,picture,sheet->size);
    unsigned char digest[32];
    char line[192];
    if (pf_sheet(sheet->actor,data,sheet->size,psa_cells+sheet->cell,sheet->cells)<=0 ||
        !mpg_sha256(data,sheet->size,digest) || memcmp(sheet->output,digest,32) ||
        !psa_rename_mask(data,sheet->size)) {
        HeapFree(GetProcessHeap(),0,data);
        snprintf(line,sizeof line,"Live PSP sprites: verification failed for the animation %s. Original kept.\r\n",sheet->name);
        mm_log(line);
        return NULL;
    }
    QueryPerformanceCounter(&end);
    QueryPerformanceFrequency(&freq);
    snprintf(line,sizeof line,"Live PSP sprites: filtered the animation %s in %lu ms.\r\n",
             sheet->name,(unsigned long)((end.QuadPart-start.QuadPart)*1000/freq.QuadPart));
    mm_log(line);
    return data;
}

/* Finished copies are kept for F5 and for the next time the animation plays.
 * Past the limit the oldest go, but never one that is in a slot now. */
static void psa_trim(void) {
    while (psa_bytes>PSA_CACHE) {
        int old=-1;
        for (int i=0;i<PSA_COUNT;++i) {
            if (!psa_copy[i].data || psa_copy[i].users) continue;
            int live=0;
            for (unsigned k=0;k<PSA_RECORDS && !live;++k)
                live=psa_record[k].tex && psa_record[k].index==i;
            if (!live && (old<0 || (int)(psa_copy[i].used-psa_copy[old].used)<0)) old=i;
        }
        if (old<0) return;
        HeapFree(GetProcessHeap(),0,psa_copy[old].data);
        psa_copy[old].data=NULL;
        psa_bytes-=psa_known[old].size;
    }
}
static const uint8_t *psa_acquire(int i,const uint8_t *picture) {
    PsaCopy *copy=&psa_copy[i];
    AcquireSRWLockExclusive(&psa_lock);
    int ready=copy->data!=NULL, refused=copy->refused;
    if (ready) {++copy->users;copy->used=++psa_clock;}
    ReleaseSRWLockExclusive(&psa_lock);
    if (ready) return copy->data;
    if (refused) return NULL;
    uint8_t *data=psa_build(i,picture);
    AcquireSRWLockExclusive(&psa_lock);
    if (!data) copy->refused=1;
    else {
        if (copy->data) HeapFree(GetProcessHeap(),0,data);
        else {copy->data=data;psa_bytes+=psa_known[i].size;}
        ++copy->users;
        copy->used=++psa_clock;
        psa_trim();
        data=copy->data;
    }
    ReleaseSRWLockExclusive(&psa_lock);
    return data;
}
static void psa_release(int i) {
    AcquireSRWLockExclusive(&psa_lock);
    --psa_copy[i].users;
    ReleaseSRWLockExclusive(&psa_lock);
}

static PsaRecord psa_find(const void *tex) {
    PsaRecord found={0};
    AcquireSRWLockShared(&psa_lock);
    for (unsigned k=0;k<PSA_RECORDS;++k)
        if (psa_record[k].tex==tex) {found=psa_record[k];break;}
    ReleaseSRWLockShared(&psa_lock);
    return found;
}
static void psa_note(const void *tex,const uint8_t *picture,int index,int psp) {
    PsaRecord *entry=NULL;
    AcquireSRWLockExclusive(&psa_lock);
    for (unsigned k=0;k<PSA_RECORDS && (!entry || entry->tex!=tex);++k)
        if (psa_record[k].tex==tex || (!entry && !psa_record[k].tex)) entry=&psa_record[k];
    if (index<0) {
        if (entry && entry->tex==tex) *entry=(PsaRecord){0};
    } else {
        if (!entry) entry=&psa_record[psa_next++%PSA_RECORDS];
        *entry=(PsaRecord){tex,picture,index,psp};
    }
    ReleaseSRWLockExclusive(&psa_lock);
}

/* Hand one version to the game's own loader. */
static void psa_show(void *tex,const uint8_t *picture,int i,const uint8_t *copy) {
    psa_load_native(tex,copy?copy:picture,NULL,-1,NULL,0);
    if (!copy) return;
    const uint8_t **at,**end;
    memcpy(&at,(uint8_t*)tex+0x50,8);
    memcpy(&end,(uint8_t*)tex+0x58,8);
    for (;at<end;++at) {
        uintptr_t offset=(uintptr_t)*at-(uintptr_t)copy;
        if (offset<psa_known[i].size) *at=picture+offset;
    }
}

static void psa_load(void *tex,const uint8_t *picture,const void *other,
                     int index,const char *name,int flags) {
    int i=InterlockedCompareExchange(&psa_ready,0,0) && !other && index==-1 && !name && !flags
          ?psa_identify(picture):-1;
    const uint8_t *copy=i<0?NULL:psa_acquire(i,picture);
    if (!copy) {
        psa_note(tex,NULL,-1,0);
        psa_load_native(tex,picture,other,index,name,flags);
        return;
    }
    int psp=psa_wants_psp();
    psa_show(tex,picture,i,psp?copy:NULL);
    psa_note(tex,picture,i,psp);
    psa_release(i);
}

/* The slot still has to hold the sheet we recorded: its palettes point there. */
static int psa_current(const PsaRecord *entry) {
    const uint8_t **at,**end;
    memcpy(&at,entry->tex+0x50,8);
    memcpy(&end,entry->tex+0x58,8);
    return at<end && (uintptr_t)*at-(uintptr_t)entry->picture<psa_known[entry->index].size &&
           psa_identify(entry->picture)==entry->index;
}

static uintptr_t psa_bind(void *tex,void *commands) {
    if (InterlockedCompareExchange(&psa_ready,0,0)) {
        PsaRecord entry=psa_find(tex);
        int psp=psa_wants_psp();
        if (entry.tex && entry.psp!=psp) {
            const uint8_t *copy=psa_current(&entry)?psa_acquire(entry.index,entry.picture):NULL;
            if (copy) {
                psa_show(tex,entry.picture,entry.index,psp?copy:NULL);
                psa_release(entry.index);
                psa_note(tex,entry.picture,entry.index,psp);
            } else psa_note(tex,NULL,-1,0);
        }
    }
    return psa_bind_native(tex,commands);
}

/* The body filter keeps working if any of this cannot be put in place. */
static void psa_install(void) {
    static const unsigned calls[]={0x326460,0x33ebab,0x323397};
    enum { COUNT=ARRAYSIZE(calls), LOAD=0x26f4b0, BIND=0x26f2d0 };
    uint8_t backup[COUNT][5];
    for (unsigned i=0;i<COUNT;++i) {
        if (!ssk_call_site(calls[i],i?BIND:LOAD)) {
            mm_log("Live PSP sprites: incompatible animation loader. Animations keep the original artwork.\r\n");
            return;
        }
        memcpy(backup[i],mm_base+calls[i],5);
    }
    psa_load_native=(PsaLoad)(mm_base+LOAD);
    psa_bind_native=(PsaBind)(mm_base+BIND);
    uint8_t *page=mm_near_page();
    if (page) {
        mm_abs_jump(page,(void*)psa_load);
        mm_abs_jump(page+16,(void*)psa_bind);
        DWORD old;
        if (VirtualProtect(page,4096,PAGE_EXECUTE_READ,&old) &&
            FlushInstructionCache(GetCurrentProcess(),page,32)) {
            unsigned n=0;
            while (n<COUNT && ssk_call_patch(calls[n],page+(n?16:0))) ++n;
            if (n==COUNT) {
                InterlockedExchange(&psa_ready,1);
                char line[112];
                snprintf(line,sizeof line,"Live PSP sprites: %d cutscene animations ready.\r\n",PSA_COUNT);
                mm_log(line);
                return;
            }
            while (n) {--n;mm_write(mm_base+calls[n],backup[n],5);}
        }
    }
    mm_log("Live PSP sprites: animation hooks could not be installed. Animations keep the original artwork.\r\n");
}
