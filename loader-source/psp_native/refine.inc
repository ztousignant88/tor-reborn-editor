/* Recover tone from local contrast. Keep the original coverage immutable.
   The same feature extraction runs during fitting and runtime conversion. */
#include "tones.inc"
static inline int pf_pick(const Px *q,const uint16_t *cell,int i,int j,int n){
    return (unsigned)j<(unsigned)n && cell[i]==cell[j]?q[j]:0;
}
static inline void pf_add(Px *colors,int *n,int z){
    if(z>0&&z<255&&*n<8){
        for(int j=0;j<*n;j++)if(colors[j]==z)return;
        colors[(*n)++]=(Px)z;
    }
}
static void pf_features(const Px *raw,int S,const Px *q,const Px *v,const uint16_t *cell,
             int w,int h,int x,int y,Px *ft,Px *colors){
    int i=y*w+x,t=q[i],N=w*h,m=0,kk=0;
    const int d[8]={-w,w,-1,1,-w-1,-w+1,w-1,w+1};
    memset(colors,255,8);
    pf_add(colors,&m,t);
    if(t<=8)pf_add(colors,&m,12-t);
    int b[4]={raw[0],raw[1],raw[S],raw[S+1]};
    int n[8];
    for(int j=0;j<8;j++)n[j]=pf_pick(q,cell,i,i+d[j],N);
    for(int rep=0;rep<2;rep++){
        int c=0,sc=-1;
        for(int k=0;k<8;k++){
            int z=v[2*k],p=v[2*k+1];
            if(!z||z==255||p<=sc)continue;
            int r=0;while(r<m&&colors[r]!=z)r++;
            if(r==m){c=z;sc=p;}
        }
        if(sc<1)break;
        pf_add(colors,&m,c);
    }
    if(t>8){
        pf_add(colors,&m,8);
        if(t%32!=4)pf_add(colors,&m,t-4);
        if(t%32&&t<188)pf_add(colors,&m,t+4);
    }
    for(int k=0;k<8;k++)pf_add(colors,&m,n[k]);
    for(int k=0;k<4;k++)pf_add(colors,&m,b[k]);
#define R(a) ft[kk++]=(Px)(a)
#define RB(a) R((a)?255:0)
    /* 96 features for candidate shades and local palette contrasts. */
    for(int j=0;j<8;j++){
        int z=colors[j],mass=0,adjacent=0,diag=0,exact=0;
        for(int k=0;k<8;k++){if(v[2*k]==z)mass=v[2*k+1];if(k<4)adjacent+=n[k]==z;else diag+=n[k]==z;}
        for(int k=0;k<4;k++)exact+=b[k]==z;
        R(mass);R(adjacent*60);R(diag*60);R(exact*60);RB(z==4);RB(z==8);
        R(z);R((z%32)*8);R(pf_tones[z][0]);R(pf_tones[z][1]);
        R(pf_tones[z][2]);R(pf_tones[z][3]);
    }
    /* 175 features for the local restored shape. */
    for(int a=-2;a<=2;a++)for(int b0=-2;b0<=2;b0++){
        int z=pf_pick(q,cell,i,i+a*w+b0,N);
        RB(!z);RB(z==4);RB(z==8);RB(z==t);RB(z==colors[1]);
        R(pf_tones[z][0]);R(z?((z-1)/32+1)*36:0);
    }
    /* 180 features for the source before reversing interpolation. */
    for(int a=-2;a<=3;a++)for(int b0=-2;b0<=3;b0++){
        int j=i+((a+2)/2-1)*w+((b0+2)/2-1);
        int z=(unsigned)j<(unsigned)N&&cell[j]==cell[i]?raw[a*S+b0]:0;
        RB(!z);RB(z==t);RB(z==colors[1]);R(pf_tones[z][0]);R(z<=12?z*20:0);
    }
    /* 48 features along and across the contour. */
    for(int k=0;k<8;k++){
        int active=0,dark=0,light=0,reach=0,total=0,gap=0;
        for(int j=1;j<=6;j++){
            int z=pf_pick(q,cell,i,i+j*d[k],N);
            if(!z){if(!gap)gap=j;continue;}
            active++;dark+=z==4;light+=z==8;total+=pf_tones[z][0];reach=j;
        }
        R(active*42);R(dark*42);R(light*42);R(reach*42);R(total/6);R(gap*42);
    }
    for(int k=0;k<4;k++){R(b[k]);R((b[k]%4)*85);}
    R((y%32)*8);R(w==128?255:0);R(v[3]);R(v[5]);R(255);
#undef RB
#undef R
}
