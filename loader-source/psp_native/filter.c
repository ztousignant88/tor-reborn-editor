/* PSP pixel recovery v4. Inputs are the game's original indexed sheets.
 * All per-pixel work happens here at load time. No filesystem or renderer calls. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <immintrin.h>
#include <intrin.h>
#include "filter.h"
#pragma clang fp contract(off)
typedef uint8_t Px;
typedef struct { int32_t left,right; uint16_t feature; int16_t split; } PfNode;
typedef struct { unsigned offset; Px limits[8]; unsigned first,count; } PfStyle;
#include <pf_model.h>
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static _Alignas(64) const Px pf_weights[]={
#embed <pf_model.bin>
};
#pragma clang diagnostic pop
_Static_assert(sizeof pf_weights==PF_BYTES && sizeof(PfNode)==12,"model layout");
#define WEIGHTS ((const float *)(const void *)pf_weights)
#define NODES ((const PfNode *)(const void *)(pf_weights+6*45056*4))
#define LEAVES ((const Px *)(NODES+PF_NODES))
static int lo(int x,int y){return x<y?x:y;}
static int hi(int x,int y){return x>y?x:y;}
static Px sat(int x){return x<0?0:x>255?255:(Px)x;}
static Px rnd(double v){return sat((int)(v+.5));}
static Px snap[256],luma[256],rowcode[256];
static int workers;
static INIT_ONCE pf_init=INIT_ONCE_STATIC_INIT;

typedef void (*Predict)(const Px *,const float *,const Px *,float *);
/* Accumulators round to float after each update, like the original Float32Array.
 * Fractional byte features use a double scale, even on the accelerated path. */
static void normalize(float *v,const Px *color,float *out){
    int best=0;
    for(int j=1;j<8;j++)if(color[j]!=255&&v[j]>v[best])best=j;
    double norm=0,top=v[best];
    for(int j=0;j<8;j++){out[j]=color[j]==255?0:(float)exp(v[j]-top);norm+=out[j];}
    for(int j=0;j<8;j++)out[j]=(float)(out[j]/norm);
}
static void baseline(const Px *ft,const float *w,const Px *color,float *out){
    float v[2][64];
    for(int l=0;l<4;l++){
        float *z=v[l&1],*prev=v[1-(l&1)];
        memset(z,0,64*sizeof(float));
        for(int i=0;i<(l?64:512);i++,w+=64){
            double a=l?prev[i]:(i==511?1:ft[i]/255.);
            if(!a)continue;
            for(int j=0;j<(l==3?8:64);j++)z[j]=(float)(z[j]+w[j]*a);
        }
        if(l<3){for(int j=0;j<63;j++)if(z[j]<0)z[j]=(float)(z[j]*.08);z[63]=1;}
    }
    normalize(v[1],color,out);
}
__attribute__((target("avx2,fma")))
static void fast(const Px *ft,const float *w,const Px *color,float *out){
    _Alignas(32) float v[2][64];
    for(int l=0;l<4;l++){
        float *z=v[l&1],*prev=v[1-(l&1)];
        __m256 acc[8];
        for(int j=0;j<8;j++)acc[j]=_mm256_setzero_ps();
        if(!l){
            for(int i=0;i<512;i++,w+=64){
                unsigned a=i==511?255:ft[i];
                if(!a)continue;
                if(a==255){
                    for(int j=0;j<8;j++)acc[j]=_mm256_add_ps(acc[j],_mm256_load_ps(w+8*j));
                }else{
                    __m256d scale=_mm256_set1_pd(a/255.);
                    for(int j=0;j<8;j++){
                        __m256d x=_mm256_cvtps_pd(_mm256_castps256_ps128(acc[j]));
                        __m256d y=_mm256_cvtps_pd(_mm256_extractf128_ps(acc[j],1));
                        x=_mm256_add_pd(x,_mm256_mul_pd(_mm256_cvtps_pd(_mm_load_ps(w+8*j)),scale));
                        y=_mm256_add_pd(y,_mm256_mul_pd(_mm256_cvtps_pd(_mm_load_ps(w+8*j+4)),scale));
                        acc[j]=_mm256_insertf128_ps(_mm256_castps128_ps256(_mm256_cvtpd_ps(x)),_mm256_cvtpd_ps(y),1);
                    }
                }
            }
        }else{
            for(int i=0;i<64;i++,w+=64){
                __m256 a=_mm256_set1_ps(prev[i]);
                for(int j=0;j<(l==3?1:8);j++)acc[j]=_mm256_fmadd_ps(_mm256_load_ps(w+8*j),a,acc[j]);
            }
        }
        for(int j=0;j<8;j++)_mm256_store_ps(z+8*j,acc[j]);
        if(l<3){for(int j=0;j<63;j++)if(z[j]<0)z[j]=(float)(z[j]*.08);z[63]=1;}
    }
    normalize(v[1],color,out);
}
static Predict predict;
__attribute__((target("xsave"))) static int has_avx_state(void){return (_xgetbv(0)&6)==6;}
static BOOL CALLBACK init_model(PINIT_ONCE once,void *arg,void **ctx){
    (void)once;(void)arg;(void)ctx;
    for(int i=0;i<256;i++){
        snap[i]=(Px)i;
        luma[i]=(Px)(int)(!i?0:i<33?i*7.7:i<64?(i-33)*6+44:i<96?(i-68)*7+18:i<128?(i-97)*6+45:i<160?(i-133)*7+30:(i-161)*7+42);
        rowcode[i]=!i?0:i<8?1:i==8?2:i<=12?3:i<=24?4:i<=32?5:i<64?6:i<96?7:i<132?8:i<161?9:10;
    }
    static const Px map[][2]={{6,4},{7,4},{9,8},{10,12},{11,12},{14,16},{15,16},{17,16},{18,20},{19,20},{23,24},{31,32},{34,8},{35,36},{37,36},{38,36},{39,40},{41,40},{42,44},{46,48},{53,52},{54,56},{55,56},{57,60},{63,32},{71,72},{73,72},{77,76},{78,80},{79,80},{83,84},{90,92},{96,32},{99,100},{120,124},{127,32},{135,136},{138,140},{147,148},{154,156},{163,164},{166,168},{174,176}};
    for(unsigned j=0;j<ARRAYSIZE(map);j++)snap[map[j][0]]=map[j][1];
    SYSTEM_INFO info;GetSystemInfo(&info);
    workers=lo(6,hi(1,(int)info.dwNumberOfProcessors/2));
    int cpu[4];__cpuid(cpu,1);
    int supported=(cpu[2]&0x18001000)==0x18001000&&has_avx_state();
    __cpuidex(cpu,7,0);
    predict=(supported&&(cpu[1]&32))?fast:baseline;
    return TRUE;
}

typedef struct {
    int w,h,S,W;
    Px *X,*G,*T,*V,*P,*Q;
    const PfStyle *style;
    uint16_t *cell;
    const int8_t *fit,*shade;
    const Px *alias;
} Grid;
static Px vote(Px a,Px b,Px c,Px d){
    return a==b||a==c||a==d?a:b==c||b==d?b:c==d?c:a;
}
static int ink(int a){return a==4||a==8;}
static int findbyte(const Px *s,int n,Px v){
    for(int i=0;i<n;i++)if(s[i]==v)return i;
    return -1;
}
static void tree_votes(const Grid *g,int x,int y,const Px *pix,const Px *z,const Px *colors,float *prob){
    int S=g->S; Px f[75],vals[8],order[4];int p=0,n=1;
    Px m=vote(z[0],z[1],z[2],z[3]);
    order[0]=m;
    int eq=0,vacant=0,edges=0,deep=0,nearby=0,remote=0,touch=0;
    for(int j=0;j<4;j++)if(findbyte(order,n,z[j])<0)order[n++]=z[j];
    for(int j=0;j<4;j++)vals[j]=snap[order[j<n?j:0]];
    vals[4]=4;vals[5]=8;vals[6]=0;vals[7]=12;
    f[p++]=m>>2; f[p++]=y%32; f[p++]=rowcode[m];f[p++]=n;
    for(int j=0;j<4;j++){
        Px v=j==0?m:j==1?0:j==2?8:4;
        f[p++]=(z[0]==v)+(z[1]==v)+(z[2]==v)+(z[3]==v);
    }
    f[p++]=m&3;
    for(int j=0;j<4;j++){f[p++]=findbyte(order,n,z[j]);f[p++]=rowcode[z[j]];}
    for(int j=-1;j<3;j++)for(int k=-1;k<3;k++){
        if((unsigned)j<2&&(unsigned)k<2)continue;
        Px s=pix[j*S+k];
        f[p++]=rowcode[s];f[p++]=s==m?1:findbyte(order,n,s)>=0?2:0;
        if(s==m)eq++;
        if(!s){vacant++;if((unsigned)k<2||(unsigned)j<2)nearby++;}
        edges+=s==8;deep+=s&&s<8;
    }
    const int off[]={-2,2,-2*S,2*S,-2*S-2,-2*S+2,2*S-2,2*S+2};
    for(int j=0;j<8;j++){
        const Px *v=pix+off[j];Px s=vote(v[0],v[1],v[S],v[S+1]);
        remote+=!s;touch+=s==m;f[p++]=rowcode[s];
    }
    f[p++]=eq;f[p++]=vacant;f[p++]=edges;f[p++]=deep;f[p++]=nearby;f[p++]=remote;f[p++]=touch;
    int stats[10]={0},n0=0,n1=0,mx=0,cent=0;
    for(int j=-2;j<=3;j++)for(int k=-2;k<=3;k++){
        if((unsigned)j<2&&(unsigned)k<2)continue;
        Px s=pix[j*S+k];
        n0+=s==m;n1+=n>1&&s==order[1];
        int q=!s?0:s<9?6:-1;
        if(q>=0){
            if(k<0)stats[q]++;
            if(k>1)stats[q+1]++;
            if(j<0)stats[q+2]++;
            if(j>1)stats[q+3]++;
        }else{
            if(j<0)stats[4]++;
            if(j>1)stats[5]++;
            mx=hi(mx,s<33?s:s%32);
        }
        cent+=s==4||s==6;
    }
    for(int j=0;j<10;j++)f[p++]=stats[j];
    f[p++]=n0;f[p++]=n1;f[p++]=cent;f[p++]=mx;f[p++]=lo(63,32+n0-n1);f[p++]=m%32;f[p++]=n>1?order[1]>>2:0;
    for(int j=0;j<2;j++){
        int k=j<n?order[j]:0;
        f[p++]=(x?((pix[-1]==k)+(pix[S-1]==k)):0)+(x+1<g->w?((pix[2]==k)+(pix[S+2]==k)):0)
              +(y?((pix[-S]==k)+(pix[1-S]==k)):0)+(y+1<g->h?((pix[S*2]==k)+(pix[S*2+1]==k)):0);
    }
    for(int j=0;j<7;j++){
        int node=pf_roots[j];
        while(node>=0){const PfNode *v=NODES+node;node=f[v->feature]<=v->split?v->left:v->right;}
        const Px *leaf=LEAVES+8*(-node-1);
        for(int k=0;k<8;k++)if(leaf[k]){
            int c=findbyte(colors,8,vals[k]);if(c>=0)prob[c]=(float)(prob[c]+leaf[k]/1785.);
        }
    }
}
#include "features.inc"
#include "profile.inc"
#include "outline.inc"
#include "refine.inc"
#include "finish.inc"
#include "sheet.inc"
#include "reduce.inc"
#include "dorgalua_xl.inc"
#include "pack.inc"
