static int paletteGroup(int v){return v<=8?0:((v-1)>>5)+1;}
static int kv(int v){return v>12?4+paletteGroup(v):v>>2;}
static int tally(const Px *z,int a){
    int n=0;for(int k=0;k<4;k++)if(z[k]==a||(a==8&&(z[k]==4||z[k]==6)))n++;
    return n;
}
static double attributes(const int8_t *coef,int a,int p,int b,int c,const Px *z,const Px *nearby){
    int v=b*256+a,n=tally(z,a),m=tally(nearby,a),u=tally(z,b);
    int group=paletteGroup(a),shade=(a>>2)%8;
    int rel=a==b?0:a==8?1:!a?2:group==paletteGroup(b)?a>b?3:4:5;
    double sum=0;
#define weight(i,k) sum+=(double)(k)*(float)(coef[((uint32_t)(i)*0x9e3779b1u)>>17]/80.)
 weight(a,1.1);
 weight(v+65536,1);
 weight(200000+a*256+c,.7);
 weight(300000+v*5+n,.75);
 weight(700000+v*5+m,.55);
 weight(1200000+n*256+a,.8);
 weight(1205000+m*256+a,.75);
 weight(1210000+a*16+lo(15,p>>4),.5);
 weight(1300000+v*5+u,.7);
 weight(1700000+rel*256+n*5+m,.8);
 weight(1705000+rel*32+group,.85);
 weight(1800000+v*256+c,.8);
 weight(19000000+rel*64+n*8+u,.65);
 weight(20000000+group*256+shade*25+n*5+m,.7);
 int d=0;
 for(int j=0;j<4;j++){
   int x=z[j],y=nearby[j];
   weight(21000000+x*256+a,.45);
   weight(23000000+y*256+a,.4);
   weight(25000000+a*16+j*4+(x==a?2:0)+(y==a?1:0),.5);
   weight(26000000+a*2048+j*256+y,.38);
   weight(27000000+a*2048+j*256+x,.48);
   if(y==0)d++;
 }

 for(int j=0;j<4;j++){
   int x=z[j],y=nearby[j],l=nearby[(j+1)&3];
   weight(40000000+x*65536+a*256+y,.55);
   weight(61000000+x*65536+a*256+b,.72);
   weight(80000000+y*65536+a*256+b,.6);
   weight(100000000+rel*1048576+((x>>2)*64+(y>>2))*64+(l>>2),.35);
   weight(120000000+a*65536+lo(l,y)*256+hi(l,y),.54);
   weight(145000000+a*65536+lo(x,z[j^1])*256+hi(x,z[j^1]),.48);
 }
 weight(170000000+v*32+n*5+m,.9);
 weight(180000000+v*32+n*5+u,.9);

 for(int j=0;j<4;j++){
    int x=z[j],y=nearby[j],m1=nearby[(j/2)+2],n1=nearby[j%2];
    weight(195000000+v*8192+j*512+x,.55);
    weight(802000000+v*8192+j*512+y,.53);
    weight(1410000000+(a<<16)+(m1<<8)+n1,.63);
    weight(1500000000+(a<<16)+(x<<8)+m1,.58);
    weight(1560000000+(a<<16)+(x<<8)+n1,.58);
 }
 weight(28000000+a*5+d,.65);
 weight(29000000+rel*125+n*25+m*5+d,.55);

#undef weight
    return sum;
}
static double accents(Grid *g,const Px *T,const Px *z,int row,double mass){
    int W=g->W,f=0,mind=10,inkN=0,deep=0,edges=0,up=0,down=0;
    double style[10]={0},maxd=0,white=0,sum=0;
    float shade[64]={0};
    const int8_t *coef=g->shade;
    for(int d=-row;d<32-row;d++)if(T[d*W]||T[d*W+1]||T[d*W-1]){
        up=hi(up,-d);down=hi(down,d);
    }
    double relative=(double)up/hi(1,up+down);
    for(int v=-2;v<=2;v++)for(int u=-2;u<=2;u++){
        if(!v&&!u)continue;
        int s=T[u+v*W],span=abs(v)+abs(u);
        if(!s){mind=lo(span,mind);edges+=span==1;continue;}
        if(s<=8){inkN++;deep+=s==4;continue;}
        double wt=span==1?.75:span==2?.25:.06,d=((s-1)%32)/32.;
        style[paletteGroup(s)]+=wt;shade[s>>2]+=wt;
        if(d>maxd)maxd=d;
        white+=wt*d;
    }
#define F(val) sum+=(double)(float)(val)*(float)(coef[f++]/90.)
    F(.8);F(.4*mass);F(edges?1.3:0);F(!edges?1.3:0);F(lo(4,mind)*.25);F(relative-.5);
    F(row/16.-1);F(up*.045);F(down*.045);F(maxd);F(white*.4);F(deep*.25);F(inkN*.09);F((edges-1)*.45);
    int dirs[]={-W,W,-1,1,-W-1,-W+1,W-1,W+1};
    for(int j=0;j<8;j++){
        int s=T[dirs[j]];F(!s?.65:0);F(s>8?.6:0);F(s==4?.45:0);F(s==8?.38:0);
    }
    for(int j=0;j<4;j++){
        int n=0,b=0,dark=0;
        for(int a=1;a<=9;a++){int s=T[dirs[j]*a];n+=!!s;b+=s>8;dark+=s==4;}
        F(n/9.);F(b/9.);F(dark/6.);
    }
    for(int j=0;j<4;j++){int a=z[j];F(!a?.45:0);F(a==4?.5:0);F(a==6?.55:0);F(a==8?.45:0);F(a>8?.5:0);}
    for(int k=1;k<=6;k++){
        double v=fmin(2,style[k])*.65;
        F(v);F(edges?v:0);
    }
    for(int k=3;k<=47;k++){F(fmin(2,shade[k])*.65);}
    for(int k=0;k<6;k++){
        double a=fmax(0,1-fabs(relative*5-k));
        F(a);F(edges?a:0);F(!T[-W]?a:0);F(!T[W]?a:0);
    }
    for(int j=0;j<4;j++)for(int k=1;k<=6;k++){F(paletteGroup(T[dirs[j]])==k?.45:0);}
#undef F
    int edge=(!T[-W]?8:0)+(!T[W]?4:0)+(!T[-1]?2:0)+!T[1];
    int ring[]={-W,-W+1,1,W+1,W,W-1,-1,-W-1};
    int tone=lo(5,rnd(5.*(float)(relative-.5)+2.5)),step=row>>2,pat=0;
    for(int j=0;j<8;j++)if(!T[ring[j]])pat|=1<<j;
#define add(i,k) sum+=(double)(k)*(float)(coef[192+(((uint32_t)(i)*0x9e3779b1u)>>18)]/90.)
 add(pat,.65);
 add(512+tone*256+pat,.8);
 add(2100+edge*8+step,.7);
 for(int j=0;j<8;j++){
   int stride=ring[j];
   int u=T[stride],v=T[2*stride],b=T[ring[(j+2)%8]],c=T[ring[(j+6)%8]];
   int l=kv(u);
   if(u>8){
      add(3000+u+edge*256,.65);
      add(8500+u+tone*256,.7);
      add(10500+u+step*256,.52);
      add(15000+u+pat*256,.7);
      add(86000+u+j*256+tone*2048,.5);
   }
   add(100000+l+edge*16+256*j,.45);
   add(105000+l+step*16+256*j,.45);
   add(110000+v+edge*256,.4);
   add(120000+v+j*256,.42);
   add(150000+u+256*kv(v)+4096*j,.55);
   add(200000+u+256*b,.51);
   add(300000+u+256*kv(b)+4096*j,.44);
   add(400000+u+256*b+65536*j,.65);
   add(1000000+u+256*b+65536*edge,.64);
   add(2100000+l+kv(b)*16+kv(c)*256+4096*edge,.37);
   int dist=1;
   while(dist<6&&T[stride*dist])dist++;
   add(2200000+j*512+dist*64+tone*8+lo(7,kv(u)),.45);
 }

#undef add
    return sum;
}
static void adjust(Grid *g,int x,int y,const Px *z){
    int i=y*g->w+x,W=g->W;
    const Px *V=g->V+i*16,*T=g->T+y*W+x;
    int list[9],score[9],count=0;
    for(int k=0;k<16;k+=2){
        int a=V[k],p=V[k+1]+(a==8?V[3]:0);
        if(a==255||a==4)continue;
        int j=count++;
        while(j&&score[j-1]<p){list[j]=list[j-1];score[j]=score[j-1];j--;}
        list[j]=a;score[j]=p;
    }
    if(!count)return;
    int b=list[0],c=count>1?list[1]:0,alt=g->alias[b],used=0,eligible=0;
    for(int j=0;j<count;j++){used|=list[j]==alt;eligible+=score[j]>=2||(alt&&alt==list[j]);}
    if(alt&&!used){list[count]=alt;score[count++]=0;eligible++;}
    int tone=g->P[i];
    if(eligible>1){
        Px u[]={T[-1],T[1],T[-W],T[W]};
        for(int j=0;j<4;j++)if(u[j]==4)u[j]=8;
        double best=-INFINITY;
        for(int j=0;j<count;j++){
            int a=list[j],p=score[j];
            if(p<2&&(!alt||a!=alt))continue;
            double v=log(p+1.5)+attributes(g->fit,a,p,b,c,z,u)*(!a||!g->P[i]?.72:.875);
            if(v>best){best=v;tone=a;}
        }
    }
    if(ink(tone)){
        double mass=log((V[3]+2.)/(V[5]+2.));
        tone=mass+1.46*accents(g,T,z,y&31,mass)>=0?4:8;
    }
    g->P[i]=tone;
}
