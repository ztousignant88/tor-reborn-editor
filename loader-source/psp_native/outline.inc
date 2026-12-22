static int sample(const Grid *g,int x,int y){
    return (unsigned)x<(unsigned)g->w&&(unsigned)y<(unsigned)g->h?g->P[y*g->w+x]:0;
}
static int edge_score(Grid *g,int x,int y,const Px *a){
    int W=g->S,dir=(!!a[0]+!!a[W]<!!a[1]+!!a[W+1])?-1:1,k=0;
    a+=dir<0;
    Px f[512]={0};
    for(int dy=-4;dy<=5;dy++)for(int dx=-4;dx<=5;dx++){
        int v=a[dx*dir+dy*W];
        f[k+(!v?0:v<=8?1:2)]=(dx>=-1&&dx<=2&&dy>=-1&&dy<=2)?255:100;k+=3;
    }
    for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++){
        if(!dx&&!dy)continue;
        int v=sample(g,x+dx*dir,y+dy),m=hi(abs(dx),abs(dy))==1;
        f[k+(!v?0:v<=8?1:2)]=m?215:135;k+=3;
        f[k++]=v==4?128:0;f[k++]=v>8?((v-1)%32+1)*6:0;
        if(m){if(v>8)f[k+((v-1)>>5)]=148;k+=6;}
    }
    for(int j=0;j<4;j++)for(int n=1;n<=5;n++){
        int v=sample(g,x+(j==0?-dir:j==1?dir:0)*n,y+(j==2?-1:j==3?1:0)*n);
        f[k++]=v?112:0;f[k++]=v>8?112:0;
    }
    double sum=0;float out[8];const Px classes[]={0,1,255,255,255,255,255,255};
    for(int j=3;j<6;j++){predict(f,WEIGHTS+j*45056,classes,out);sum+=out[1];}
    return rnd(100*sum/3);
}
static int fringe(const Px *a,int d,int w,int S){
    a+=abs(d)==w?(d<0?-2*S:2*S):2*d;
    return (a[0]>8)+(a[1]>8)+(a[S]>8)+(a[S+1]>8);
}
static int step_edge(Grid *g,int x,int y,int u,int v,int flip){
#define A(a,b) sample(g,x+u*(flip?(b):(a)),y+v*(flip?(a):(b)))
    if(!ink(A(0,2))||A(1,2)<=8||A(-1,1)||A(-1,2))return 0;
    for(int k=1;k<=3;k++)if(!ink(A(1,-k))||A(0,-k))return 0;
    return A(2,-1)>8&&ink(A(2,0))&&A(2,1)>8;
#undef A
}
static void outline(Grid *g,int x,int y,const Px *pix,const Px *z){
    int w=g->w,i=y*w+x,n=0,black=0,adj=0,empty=0,thick=0,inside=0,kind;
    const Px *P=g->P+i;
    if(*P||!x||!y||x==w-1||y==g->h-1)return;
    int dirs[]={-1,1,-w,w};
    for(int j=0;j<4;j++){
        if(z[j]&&!ink(z[j]))return;
        n+=!!z[j];
        int d=dirs[j];
        adj+=ink(P[d]);black+=P[d]==4;empty+=!P[d];
        if(P[d]>8){inside++;thick+=fringe(pix,d,w,g->S)>2;}
    }
    if(n<2||!empty||!adj)return;
    if(inside)kind=!!thick;
    else if(n==2){
        int dx=(!z[1]&&!z[3])?-1:(!z[0]&&!z[2])?1:0;
        int dy=(!z[2]&&!z[3])?-w:(!z[0]&&!z[1])?w:0;
        int d=dx?dx:dy;
        if(!d||!ink(P[d])||P[-d]||adj<2)return;
        int f=fringe(pix,d,w,g->S),aligned=0;
        for(int j=-1;j<=1;j+=2){
            int s=j*(dx?w:1);
            aligned|=ink(P[s])&&P[s+d]>8&&!P[-s]&&ink(P[-s+d]);
        }
        kind=aligned&&f==2&&P[d]==4?7:f?4:6;
    }else{
        if(n!=3)return;
        int u=(!z[0]||!z[2])?1:-1,v=(!z[0]||!z[1])?1:-1;
#define A(a,b) sample(g,x+u*(a),y+v*(b))
        if(!ink(A(1,0))||!ink(A(0,1))||A(-1,0)||A(0,-1)||A(1,1)<=8)return;
        if(step_edge(g,x,y,u,v,0)||step_edge(g,x,y,u,v,1))kind=2;
        else if(ink(A(2,0))&&ink(A(0,2))&&A(2,1)>8&&A(1,2)>8&&!A(2,-1)&&!A(-1,2))kind=3;
        else kind=5;
#undef A
    }
    int limit=g->style->limits[kind];
    if(!limit||(limit<=100&&edge_score(g,x,y,pix)>=limit))g->Q[i]=black?4:8;
}
