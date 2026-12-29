/* Dedicated to the verified primary XL body. Input is the stock indexed sheet.
 * The shared classifier collapses several of its dark violet shades to black.
 * No pose IDs, sheet positions or external art enter this classifier.
 * Coefficients are signed little-endian int16. Accumulation stays in int32:
 * at most 1013 active features, then L1 column sums below 65536.
 * Q9 activations, including the bias. All machines take the same integer path. */
#include "dorgalua_codes.inc"
enum { XL_IN=2592, XL_H=64, XL_W=512, XL_ROWS=440, XL_PITCH=2*XL_W+16 };
_Static_assert(ARRAYSIZE(xl_slot)==256 && ARRAYSIZE(xl_band)==256 &&
               ARRAYSIZE(xl_output)==47, "XL palette layout");
_Static_assert(PF_XL_OFFSET+(XL_IN+3*XL_H)*XL_H*2==PF_BYTES,"XL model size");
typedef struct {
    LONG next;
    Px *indices,*mask;
    const uint16_t *band;
    const Px *slot;
} XlJob;

static inline void xl_add(int *v,const int16_t *w){
    for(int j=0;j<XL_H;j++)v[j]+=w[j];
}
static inline void xl_activate(int *v,int scale){
    for(int j=0;j<XL_H-1;j++){
        int a=v[j];
        /* Round the leaky ReLU (slope 2/25) to nearest, ties away from zero. */
        if(a<0){
            int d=25*scale;
            v[j]=-lo(32767,(int)((-2LL*a+d/2)/d));
        }else v[j]=lo(32767,(a+scale/2)/scale);
    }
    v[XL_H-1]=512;
}
static Px xl_predict(const Px *slot,const uint16_t *band){
    const int16_t *w=(const int16_t *)(const void *)(pf_weights+PF_XL_OFFSET);
    _Alignas(32) int v[XL_H]={0},next[XL_H];
    xl_add(v,w+XL_H*slot[0]);
    xl_add(v,w+XL_H*(79+slot[1]));
    xl_add(v,w+XL_H*(158+slot[XL_PITCH]));
    xl_add(v,w+XL_H*(237+slot[XL_PITCH+1]));
    int pos=316;
    for(int i=-7;i<=8;i++)for(int j=-7;j<=8;j++){
        if((unsigned)i<2 && (unsigned)j<2)continue;
        unsigned bits=band[i*XL_PITCH+j];
        while(bits){
            unsigned bit=(unsigned)__builtin_ctz(bits);
            xl_add(v,w+XL_H*(pos+bit));
            bits&=bits-1;
        }
        pos+=9;
    }
    xl_add(v,w+XL_H*(XL_IN-1));
    xl_activate(v,32);
    w+=XL_IN*XL_H;
    for(int layer=0;layer<3;layer++){
        memset(next,0,sizeof next);
        for(int i=0;i<XL_H;i++,w+=XL_H){
            int a=v[i];
            for(int j=0;j<XL_H;j++)next[j]+=a*w[j];
        }
        if(layer==2)break;
        xl_activate(next,1024);
        memcpy(v,next,sizeof v);
    }
    unsigned best=0;
    for(unsigned j=1;j<ARRAYSIZE(xl_output);j++)if(next[j]>next[best])best=j;
    return xl_output[best];
}
static void xl_work(XlJob *job){
    for(;;){
        int y=InterlockedIncrement(&job->next)-1;
        if(y>=XL_ROWS)return;
        for(int x=0;x<XL_W;x++){
            int k=2*(y*XL_PITCH+x);
            const Px *p=job->slot+k;
            Px c=(p[0]|p[1]|p[XL_PITCH]|p[XL_PITCH+1])?xl_predict(p,job->band+k):0;
            Px alpha=c?255:0;
            for(int j=0;j<4;j++)for(int i=0;i<4;i++){
                int offset=(4*y+j)*(4*XL_W)+4*x+i;
                job->indices[offset]=c;
                job->mask[4*offset+2]=(Px)(255-alpha);
                job->mask[4*offset+3]=alpha;
            }
        }
    }
}
static void CALLBACK xl_bg(PTP_CALLBACK_INSTANCE instance,void *arg,PTP_WORK task){
    (void)instance;(void)task;
    xl_work((XlJob *)arg);
}
static int xl_restore(Px *src,Px *mask,int w,int h){
    if(w!=XL_W||h!=XL_ROWS)return -1;
    const int n=XL_PITCH*(2*XL_ROWS+16);
    Px *buf=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,3*n);
    if(!buf)return -1;
    Px *slot=buf+8*XL_PITCH+8;
    uint16_t *band=(uint16_t *)(void *)(buf+n)+8*XL_PITCH+8;
    /* Cache the 2x samples before replacing any 4x blocks. */
    for(int y=0;y<2*h;y++)for(int x=0;x<2*w;x++){
        Px c=src[8*y*w+2*x];
        if(xl_slot[c]==255){HeapFree(GetProcessHeap(),0,buf);return -1;}
        slot[y*XL_PITCH+x]=xl_slot[c];
        band[y*XL_PITCH+x]=xl_band[c];
    }
    XlJob job={0,src,mask,band,slot};
    PTP_WORK task=workers>1?CreateThreadpoolWork(xl_bg,&job,NULL):NULL;
    if(task)for(int j=1;j<workers;j++)SubmitThreadpoolWork(task);
    xl_work(&job);
    if(task){WaitForThreadpoolWorkCallbacks(task,FALSE);CloseThreadpoolWork(task);}
    HeapFree(GetProcessHeap(),0,buf);
    return 3;
}
