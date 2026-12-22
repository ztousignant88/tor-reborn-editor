static void classify(Grid *g,int x,int y,const Px *pix,const Px *z){
    int S=g->S,W=g->W,row=y&31,i=y*g->w+x;
    Px ft[512],colors[8]={0,4,8,12,255,255,255,255};
    int p=0;
    for(int j=0;j<4;j++){
        int t=snap[z[j]],k=4;
        if(t<=12)continue;
        while(colors[k]<t)k++;
        if(colors[k]!=t){
            for(int a=7;a>k;a--)colors[a]=colors[a-1];
            colors[k]=t;
        }
    }
#define F(a) ft[p++]=(a)
#define B(a) F((a)?255:0)
    for(int j=-2;j<=3;j++)for(int k=-2;k<=3;k++){
        Px t=pix[j*S+k],s=snap[t];
        B(!t);B(s==4);B(s==8);F(luma[t]);B(s==colors[4]);B(s==colors[5]);B(s==12);
    }
    for(int j=-3;j<=4;j++)for(int k=-3;k<=4;k++){
        const Px *t=pix+2*k+2*j*S;
        int sum=0;
        for(int q=0;q<4;q++){Px e=t[(q>>1)*S+(q&1)];sum+=!e?0:e<=8?27:44+(luma[e]>>4);}
        F(sum);
    }
    for(int j=0;j<4;j++){
        int t=z[j],s=snap[t];
        F(t);F(t%32*8);F(t%4*80);B(s==colors[6]);B(s==colors[7]);B(s>12);
    }
    for(int j=4;j<6;j++){
        int s=colors[j]==255?0:colors[j];
        for(int k=0;k<6;k++){B(s&&(s>>5)==k);}
        F(luma[s]);B(s);
    }
    F(row*8);B(row<16);B(row>24);B(2*g->w+16>300);
    for(int j=0;j<4;j++){
        int stride=(int[]){-1,1,-S,S}[j],cur=(int[]){0,1,0,S}[j],n=0;
        while(n<8&&pix[cur+n*stride])n++;
        F(n*31);
    }
    for(int j=0;j<4;j++){
        int s=j&1?1:-1,v=j>1?S:-S,r[5]={s,v,s+v,s*2,v*2};
        const Px *t=pix+(j&1)+(j>1?S:0);
        for(int k=0;k<5;k++){B(t[r[k]]==z[j]);}
    }
    Px *G=g->G+y*W+x;
#define AT(a,b) ((unsigned)(row+(b))>=32?0:G[(a)+(b)*W])
    for(int j=0;j<8;j++){
        int ux=(int[]){0,0,-1,1,-1,1,-1,1}[j],uy=(int[]){-1,1,0,0,-1,-1,1,1}[j];
        int run=0,first=0,outer=0,count=0,light=0,dark=0,edge=0;
        for(int t=1;t<=16;t++){
            int s=AT(t*ux,t*uy);
            if(!s)continue;
            if(run==t-1)run=t;
            if(!first)first=t;
            outer=t;count++;dark+=s<=8;edge+=s==8&&t<=3;light+=luma[s];
        }
        F(lo(5,run)*51);F(sat(run*16));F(sat(outer*16));F(first?sat(first*42):255);
        F(sat(count*16));F(sat(dark*42));F(rnd((double)light/hi(count,1)));F(edge*85);
    }
    int top=0,base=0;
    for(int j=-row;j<32-row;j++)if(AT(0,j)||AT(1,j)||AT(-1,j)){
        top=hi(-j,top);base=hi(j,base);
    }
    F(sat(top*9));F(sat(base*9));F(rnd(255.*top/hi(1,base+top)));F(rnd(255.*(base+top)/32));
    int basis=0;
    for(int j=-2;j<=2;j++)for(int k=-2;k<=2;k++){
        int s=AT(k,j);F(!s?0:s<=8?123:255);F(s>>5?sat((s>>5)*43):s>8?30:0);
        basis+=abs(j)<=1&&abs(k)<=1&&s>8;
    }
    F(basis*28);
    for(int t=0;t<8;t++){F(rnd((row-4*t+2)*63.75));}
    F(255);
#undef AT
#undef B
#undef F
    float prob[8]={0},out[8];
    tree_votes(g,x,y,pix,z,colors,prob);
    for(int j=0;j<3;j++){
        predict(ft,WEIGHTS+j*45056,colors,out);
        for(int k=0;k<8;k++)prob[k]=(float)(prob[k]+(.85/3)*out[k]);
    }
    int best=0,m=0;
    for(int k=0;k<8;k++){
        if(prob[k]>prob[best])best=k;
        if(g->alias||g->style->count){
            Px v=rnd(255.*prob[k]/1.85);
            g->V[16*i+2*k]=colors[k];g->V[16*i+2*k+1]=v;
            if(v>m){m=v;g->T[y*W+x]=colors[k];}
        }
    }
    g->P[i]=colors[best];
}
