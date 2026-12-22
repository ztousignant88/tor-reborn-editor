/* Same shade models on all verified bodies. Select by surface and local
   edge exposure. Never sample across a frame or alter pixel coverage. */
static void pf_tone_row(Grid *g,int y){
    int w=g->w;
    for(int x=0;x<w;x++){
        int i=y*w+x;
        Px base=g->Q[i];
        g->P[i]=base;
        if(!base||!g->cell[i])continue;
        const Px *raw=g->X+2*(x+y*g->S);
        Px f[512],colors[8];
        pf_features(raw,g->S,g->Q,g->V+16*i,g->cell,w,g->h,x,y,f,colors);
        int band=base<=4?0:base<=8?2:base<=12?4:base<=32?5:base<=64?6:
                 base<=128?7:base<=156?8:9;
        if(band<4&&raw[0]==8&&raw[1]==8&&raw[g->S]==8&&raw[g->S+1]==8)
            band=(f[145]?10+band/2:band+1);
        float probs[8];
        predict(f,WEIGHTS+PF_TONE_WEIGHTS+45056*band,colors,probs);
        int best=0;
        for(int k=1;k<8;k++)if(probs[k]>probs[best])best=k;
        const Px t=colors[best];
        /* Require clear support before changing an existing shade. */
        if(best && probs[best] > 2.25f*probs[0] && probs[best]>.66f &&
           t && t<=188 && !(t%4) && t!=68 && t!=128 && t!=132 && t!=160)
            g->P[i]=t;
    }
}
