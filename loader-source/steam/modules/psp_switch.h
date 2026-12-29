/* Two native draw requests cover both roster and scripted actors. The renderer
 * resolves the primary or attack sheet, mask, palette and texture IDs together.
 * Keep source addresses stable while any draw can still reference them. */
enum { PSL_SLOTS=105, PSL_STRIDE=0x70, PSL_SPACE=0x11e000 };
typedef struct {
    const void *owner;
    const uint8_t *filtered;
    unsigned actor;
    int index;
} PslBinding;
static PslBinding psl_bindings[PSL_SLOTS];
static SRWLOCK psl_binding_lock=SRWLOCK_INIT;
volatile LONG psl_epoch;
static volatile LONG psl_shown;

typedef unsigned char (*PslDraw)(void *,void *,const uint8_t *,unsigned,unsigned,void *);
static PslDraw psl_draw_native;

/* The stock and reconstructed primary sheets have different coverage.
 * They used to share the same BTX name, so the unit viewer could reuse
 * a mask created for the other silhouette. Give only the alternate RAM
 * copy a separate name. Never edit index data, aura, mip table or pixels. */
static void psl_distinguish_mask(uint8_t *body,unsigned bytes,unsigned id){
    if(bytes<64 || id>=256 || mpg_u32(body+8)!=32)return;
    unsigned end=mpg_u32(body+12);
    if(end>bytes || end<112)return;
    uint8_t *primary=body+32;
    if(memcmp(primary,"pakd",4) || mpg_u32(primary+4)!=3)return;
    unsigned off=mpg_u32(primary+16);
    if(off>end-32-64)return;
    uint8_t *mask=primary+off;
    if(memcmp(mask,"btx\0",4) || mpg_u32(mask+36)!=52 || mpg_u32(mask+24)<64)return;
    const char hex[]="0123456789abcdef";
    char name[]="~R00_mask";
    name[2]=hex[id>>4];name[3]=hex[id&15];
    memcpy(mask+52,name,sizeof name);
}

static int psl_keep_source(int i,const uint8_t *src,unsigned size){
    PslStream *s=psl_stream+i;
    if (InterlockedCompareExchangePointer(&s->original,NULL,NULL)) return 1;
    void *copy=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,(SIZE_T)size+16);
    if (!copy) return 0;
    memcpy(copy,src,size);
    psl_distinguish_mask(copy,size,(unsigned)i);
    if (InterlockedCompareExchangePointer(&s->original,copy,NULL))
        HeapFree(GetProcessHeap(),0,copy);
    return 1;
}

/* A body of several slots (Dorgalua XL) needs them in a row. The game then
 * pushes the bodies it still holds together (0x2E4F90): the same bytes in
 * another slot. Their bindings move along, once the bytes there are proved. */
static void psl_follow(const void *owner,const uint8_t *table,const uint8_t *base,unsigned stored,const PslBinding *was) {
    for(unsigned j=0;j<PSL_SLOTS;j++){
        int16_t id,other;
        memcpy(&id,table+j*PSL_STRIDE,2);
        if(id<0 || (unsigned)(int)id==stored || psl_bindings[j].owner)continue;
        /* The game draws from the first slot of a body. */
        unsigned first=0;
        while(first<j && (memcpy(&other,table+first*PSL_STRIDE,2),other!=id))first++;
        if(first<j)continue;
        for(unsigned k=0;k<PSL_SLOTS;k++){
            if(was[k].owner!=owner || was[k].actor!=(unsigned)(int)id)continue;
            const PslBody *body=psl_known+was[k].index;
            const uint8_t *at=base+j*PSL_SPACE;
            unsigned char digest[32];
            if(body->size<=(PSL_SLOTS-j)*PSL_SPACE && mm_readable(at,body->size) &&
               mpg_sha256(at,body->size,digest) && !memcmp(digest,body->output,32)){
                psl_bindings[j]=(PslBinding){owner,at,was[k].actor,was[k].index};
                break;
            }
        }
    }
}

/* Native storage recycles slots, including multiple slots for the XL unit.
 * Only pair a slot after verifying the actual bytes copied by the game.
 * A custom body reusing an actor number cannot inherit its old binding. */
static void psl_record(void *owner,unsigned actor,const uint8_t *body,int index) {
    const uint8_t *table=owner;
    if(!mm_readable(table,0x2df8)) return;
    const uint8_t *base=NULL;
    memcpy(&base,table+0x2df0,sizeof base);
    PslBinding was[PSL_SLOTS];
    AcquireSRWLockExclusive(&psl_binding_lock);
    memcpy(was,psl_bindings,sizeof was);
    int assigned=0;
    for(unsigned j=0;j<PSL_SLOTS;j++){
        int16_t id;
        memcpy(&id,table+j*PSL_STRIDE,2);
        PslBinding *slot=psl_bindings+j;
        if(slot->owner!=owner || (unsigned)(int)id!=slot->actor || slot->actor==actor)
            *slot=(PslBinding){0};
        if((unsigned)(int)id!=actor || assigned || !base || index<0)continue;
        size_t size=psl_known[index].size;
        if(size>(PSL_SLOTS-j)*PSL_SPACE)continue;
        const uint8_t *stored=base+j*PSL_SPACE;
        if(!mm_readable(stored,size)||memcmp(stored,body,size))continue;
        *slot=(PslBinding){owner,stored,actor,index};
        assigned=1;
    }
    if(base)psl_follow(owner,table,base,actor,was);
    ReleaseSRWLockExclusive(&psl_binding_lock);
}

static const uint8_t *psl_source(void *owner,void *ref,const uint8_t *pack,unsigned id) {
    uintptr_t delta=(uintptr_t)ref-(uintptr_t)owner-8;
    int i=-1;
    if (delta<PSL_STRIDE*PSL_SLOTS && delta%PSL_STRIDE==0) {
        AcquireSRWLockShared(&psl_binding_lock);
        PslBinding entry=psl_bindings[delta/PSL_STRIDE];
        ReleaseSRWLockShared(&psl_binding_lock);
        if(entry.owner==owner && entry.filtered==pack && entry.actor==id)
            i=entry.index;
    } else {
        for(int k=0;k<PSL_COUNT;k++){
            if(InterlockedCompareExchangePointer(&psl_stream[k].retained,NULL,NULL)==pack){i=k;break;}
        }
    }
    if(i<0 || mpg_u32(pack+16)!=psl_known[i].size)return NULL;
    return InterlockedCompareExchangePointer(&psl_stream[i].original,NULL,NULL);
}
static unsigned char psl_draw(void *owner,void *ref,const uint8_t *pack,unsigned id,unsigned sheet,void *flag){
    LONG epoch=InterlockedCompareExchange(&psl_epoch,0,0);
    const uint8_t *selected=pack;
    int announce=epoch!=InterlockedCompareExchange(&psl_shown,0,0);
    if(pack && sheet<=1 && ((epoch&1) || announce)){
        const uint8_t *original=psl_source(owner,ref,pack,id);
        if(original && (epoch&1))selected=original;
        if(!original)announce=0;
    }else announce=0;
    unsigned char result=psl_draw_native(owner,ref,selected,id,sheet,flag);
    if(result && announce && InterlockedCompareExchange(&psl_epoch,0,0)==epoch &&
       InterlockedExchange(&psl_shown,epoch)!=epoch)
        mm_log(epoch&1?"Live PSP sprites: drawing Reborn sheets.\r\n":
                       "Live PSP sprites: drawing PSP sheets.\r\n");
    return result;
}

static int psl_button(UINT msg,WPARAM key,LPARAM bits,int focused,int mods) {
    if (!focused || mods || msg!=WM_KEYDOWN || key!=VK_F5 ||
        !InterlockedCompareExchange(&psl_ready,0,0))return 0;
    if (!(bits&(1L<<30))) {
        LONG epoch=InterlockedIncrement(&psl_epoch);
        mm_log((epoch&1)?"Live PSP sprites: F5 selected Reborn.\r\n":
                         "Live PSP sprites: F5 selected PSP.\r\n");
    }
    return 1;
}
