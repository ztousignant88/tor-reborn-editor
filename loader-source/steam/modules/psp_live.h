/* Steam 1.0.8.0. The roster, preload callbacks and ordinary combat actors
 * submit the inner, two-sheet body to the same cache. The game copies that
 * buffer synchronously. A scripted actor can instead retain its own body
 * pointer. Keep those exceptional replacements alive for the session.
 * Never replace an outer archive, portrait, draw callback or GPU texture. */
#include "filter.h"

typedef struct {
    unsigned char input[32], output[32];
    uint32_t size;
    const char *actor;
} PslBody;
static const PslBody psl_known[] = {
#include <psp_live_catalog.h>
};
enum { PSL_COUNT = ARRAYSIZE(psl_known), PSL_MAX = 20*1024*1024 };
typedef struct {
    void *volatile retained, *volatile original;
    volatile LONG reported;
} PslStream;
static PslStream psl_stream[PSL_COUNT];
static volatile LONG psl_ready, psl_error;

#include "psp_switch.h"

static int psl_identify(const uint8_t *pack,unsigned bytes,unsigned *pad) {
    if (bytes<32 || bytes>PSL_MAX || !mm_readable(pack,bytes) ||
        memcmp(pack,"pakd",4) || mpg_u32(pack+4)!=2) return -1;
    unsigned total=mpg_u32(pack+16);
    /* Variants include a trailing 16-byte alignment block. It is not part
     * of the identity. Never classify by actor ID or file name alone. */
    if (total<32 || total>bytes || (bytes!=total && bytes-total!=16)) return -1;
    unsigned char digest[32];
    if (!mpg_sha256(pack,total,digest)) return -1;
    for (int i=0;i<PSL_COUNT;++i) {
        if (!memcmp(psl_known[i].input,digest,32)) {
            *pad=bytes-total;
            return i;
        }
    }
    return -1;
}

/* Input is the original pack supplied by the game. No replacement sprite files.
 * Reject a failed reconstruction before the loader can see it. */
static void *psl_filter(int i,const uint8_t *pack,unsigned bytes) {
    const PslBody *body=&psl_known[i];
    if (!body->size || body->size>PSL_MAX) return NULL;
    unsigned char *data=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,(SIZE_T)body->size+16);
    if (!data) return NULL;
    LARGE_INTEGER start,end,freq;
    QueryPerformanceCounter(&start);
    unsigned char digest[32];
    if (!pf_rebuild((unsigned)i,pack,bytes,data,body->size) ||
        !mpg_sha256(data,body->size,digest) || memcmp(body->output,digest,32)) {
        HeapFree(GetProcessHeap(),0,data);
        if (!InterlockedExchange(&psl_error,1)) {
            char line[160];
            snprintf(line,sizeof line,"Live PSP sprites: verification failed for %s. Original body retained.\r\n",body->actor);
            mm_log(line);
        }
        return NULL;
    }
    if (!psl_keep_source(i,pack,bytes)) {
        HeapFree(GetProcessHeap(),0,data);
        mm_log("Live PSP sprites: insufficient memory for switching. Using original body.\r\n");
        return NULL;
    }
    if (!InterlockedExchange(&psl_stream[i].reported,1)) {
        char line[160];
        QueryPerformanceCounter(&end);
        QueryPerformanceFrequency(&freq);
        snprintf(line,sizeof line,"Live PSP sprites: filtered %s from game memory in %lu ms.\r\n",
                 body->actor,(unsigned long)((end.QuadPart-start.QuadPart)*1000/freq.QuadPart));
        mm_log(line);
    }
    return data;
}

typedef uintptr_t (*PslStore)(void *,const uint8_t *,unsigned,unsigned);
typedef const uint8_t *(*PslLookup)(void *,unsigned,unsigned,unsigned *);
static PslStore psl_store_native;
static PslLookup psl_lookup_native;

static uintptr_t psl_store(void *cache,const uint8_t *pack,unsigned bytes,unsigned actor) {
    unsigned pad=0;
    int i=InterlockedCompareExchange(&psl_ready,0,0)?psl_identify(pack,bytes,&pad):-1;
    if (i<0) {
        uintptr_t result=psl_store_native(cache,pack,bytes,actor);
        if (psl_ready) psl_record(cache,actor,NULL,-1);
        return result;
    }
    unsigned n=psl_known[i].size;
    /* Keep the same number of native slots, including the XL case. */
    if ((n+pad-1)/0x11e000 != (bytes-1)/0x11e000)
        return psl_store_native(cache,pack,bytes,actor);
    uint8_t *body=psl_filter(i,pack,bytes-pad);
    if (!body) return psl_store_native(cache,pack,bytes,actor);
    if (pad) memcpy(body+n,pack+bytes-pad,pad);
    uintptr_t result=psl_store_native(cache,body,n+pad,actor);
    psl_record(cache,actor,body,i);
    HeapFree(GetProcessHeap(),0,body);
    return result;
}

static const uint8_t *psl_lookup(void *resources,unsigned kind,unsigned id,unsigned *out) {
    if (kind!=5 || out || !InterlockedCompareExchange(&psl_ready,0,0))
        return psl_lookup_native(resources,kind,id,out);
    unsigned bytes=0,pad=0;
    const uint8_t *pack=psl_lookup_native(resources,kind,id,&bytes);
    int i=psl_identify(pack,bytes,&pad);
    if (i<0) return pack;
    PslStream *entry=&psl_stream[i];
    void *prior=InterlockedCompareExchangePointer(&entry->retained,NULL,NULL);
    if (prior) return prior;
    void *body=psl_filter(i,pack,bytes-pad);
    if (!body) return pack;
    prior=InterlockedCompareExchangePointer(&entry->retained,body,NULL);
    if (prior) HeapFree(GetProcessHeap(),0,body);
    return prior?prior:body;
}

#include "psp_scene.h"

static void psl_install(const wchar_t *config) {
    static const unsigned calls[]={0x2eefd4,0x2efc5d,0x2f057a,0x31f041,0x320d2f,0x323880,0x2e5211,0x33ec60};
    enum { COUNT=ARRAYSIZE(calls), STORE=0x2e4bf0, LOOKUP=0x350380, DRAW=0x2e5220 };
    uint8_t backup[COUNT][5];
    for (unsigned i=0;i<COUNT;i++) {
        if (!ssk_call_site(calls[i],i<5?STORE:i==5?LOOKUP:DRAW)) {
            mm_log("Live PSP sprites: incompatible resource loader. Original artwork retained.\r\n");
            return;
        }
        memcpy(backup[i],mm_base+calls[i],5);
    }
    (void)config;
    psl_store_native=(PslStore)(mm_base+STORE);
    psl_lookup_native=(PslLookup)(mm_base+LOOKUP);
    psl_draw_native=(PslDraw)(mm_base+DRAW);
    uint8_t *page=mm_near_page();
    if (page) {
        mm_abs_jump(page,(void*)psl_store);
        mm_abs_jump(page+16,(void*)psl_lookup);
        mm_abs_jump(page+32,(void*)psl_draw);
        DWORD old;
        if (VirtualProtect(page,4096,PAGE_EXECUTE_READ,&old) &&
            FlushInstructionCache(GetCurrentProcess(),page,48)) {
            unsigned n=0;
            while (n<COUNT && ssk_call_patch(calls[n],page+(n<5?0:n==5?16:32))) ++n;
            if (n==COUNT) {
                InterlockedExchange(&psl_ready,1);
                char line[112];
                snprintf(line,sizeof line,"Live PSP sprites: on demand, %d stock bodies. No disk cache.\r\n",PSL_COUNT);
                mm_log(line);
                psa_install();
                return;
            }
            while (n) {--n;mm_write(mm_base+calls[n],backup[n],5);}
        }
    }
    /* Even if the OS refuses rollback, an unarmed wrapper delegates unchanged. */
    mm_log("Live PSP sprites: registration failed. Original artwork retained.\r\n");
}
