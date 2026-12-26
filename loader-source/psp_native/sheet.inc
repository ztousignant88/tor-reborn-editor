typedef struct {Grid *g; LONG next; int refine;} Job;
static void work(Job *job){
    Grid *g=job->g;
    int S=g->S;
    for(;;){
        int y=InterlockedIncrement(&job->next)-1;
        if(y>=g->h)return;
        if(job->refine){pf_tone_row(g,y);continue;}
        for(int x=0;x<g->w;x++){
            const Px *a=g->X+2*(y*S+x);
            if(!(a[0]|a[1]|a[S]|a[S+1]))continue;
            const Px z[]={a[0],a[1],a[S],a[S+1]};
            classify(g,x,y,a,z);
        }
    }
}
static void CALLBACK bg(PTP_CALLBACK_INSTANCE instance,void *arg,PTP_WORK task){
    (void)instance;(void)task;work((Job*)arg);
}
static int restore(const PfStyle *style,const PfCell *cells,Px *src,Px *mask,int w,int h){
    int S=w*2+32,W=w+32,N=w*h,K=S*(2*h+32),M=W*(h+64);
    Px *base=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,K+2*M+20*N+1);
    if(!base)return -1;
    Grid g={.w=w,.h=h,.S=S,.W=W,.X=base+16*S+16,.G=base+K+16*W+16,.style=style,
            .T=base+K+M+16*W+16,.V=base+K+2*M,.P=base+K+2*M+16*N,.Q=base+K+2*M+17*N};
    g.cell=(uint16_t *)(void *)(base+((K+2*M+18*N+1)&~1));
    for(unsigned j=0;j<style->count;j++){
        const unsigned short *r=cells[j];
        if(r[0]+r[2]>w||r[1]+r[3]>h){HeapFree(GetProcessHeap(),0,base);return -1;}
        for(int y=r[1];y<r[1]+r[3];y++)
            for(int x=r[0];x<r[0]+r[2];x++)g.cell[y*w+x]=(uint16_t)(j+1);
    }
    if(style->offset){
        g.alias=pf_weights+style->offset;
        g.fit=(const int8_t *)g.alias+256;g.shade=g.fit+32768;
    }
    for(int y=0;y<2*h;y++)for(int x=0;x<2*w;x++)g.X[y*S+x]=src[8*y*w+2*x];
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        const Px *t=g.X+2*(y*S+x);
        Px a=t[0],b=t[1],c=t[S],d=t[S+1];
        if(!a+!b+!c+!d>=2)continue;
        int v=vote(a,b,c,d);
        g.G[y*W+x]=v?v:b?b:d;
    }
    Job job={&g,0,0};
    PTP_WORK task=workers>1?CreateThreadpoolWork(bg,&job,NULL):NULL;
    if(task)for(int j=1;j<workers;j++)SubmitThreadpoolWork(task);
    work(&job);
    if(task)WaitForThreadpoolWorkCallbacks(task,FALSE);
    for(int pass=g.alias?0:1;pass<2;pass++){
        if(pass)memcpy(g.Q,g.P,N);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            const Px *a=g.X+2*(y*S+x);
            if(!(a[0]|a[1]|a[S]|a[S+1]))continue;
            const Px z[]={a[0],a[1],a[S],a[S+1]};
            if(pass)outline(&g,x,y,a,z);else adjust(&g,x,y,z);
        }
    }
    if(style->count){
        job.next=0;job.refine=1;
        if(task)for(int j=1;j<workers;j++)SubmitThreadpoolWork(task);
        work(&job);
        if(task)WaitForThreadpoolWorkCallbacks(task,FALSE);
        g.Q=g.P;
    }
    if(task)CloseThreadpoolWork(task);
    int changed=0;
    for(int y=0;y<4*h;y++)for(int x=0;x<4*w;x++){
        int i=y*4*w+x;
        Px c=g.Q[(y>>2)*w+(x>>2)],alpha=c?255:0;
        if(src[i]!=c)changed|=1;
        if(mask[4*i+2]!=255-alpha||mask[4*i+3]!=alpha)changed|=2;
        src[i]=c;mask[4*i+2]=255-alpha;mask[4*i+3]=alpha;
    }
    HeapFree(GetProcessHeap(),0,base);
    return changed;
}
