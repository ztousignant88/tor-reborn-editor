/* Doors, chairs, graves and other objects. The trained steps expect a character's
 * colours and leave dark specks on these. Keep one of the block's own colours. */
static int reduce(Px *src,Px *mask,int w,int h){
    int changed=0,W=4*w;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        Px *a=src+4*(y*W+x),*m=mask+16*(y*W+x),c=0;
        int count[256]={0},best=0;
        for(int j=0;j<4;j++)for(int i=0;i<4;i++)count[a[j*W+i]]+=(j==1||j==2)&&(i==1||i==2)?257:256;
        /* 256 per pixel, plus the centre pixels once more as the vote. */
        if(count[0]>>8<8)for(int k=1;k<256;k++){
            int v=(count[k]>>8)+(count[k]&255);
            if(v&&v>=best){best=v;c=(Px)k;}
        }
        Px alpha=c?255:0;
        for(int j=0;j<4;j++)for(int i=0;i<4;i++){
            Px *p=a+j*W+i,*q=m+4*(j*W+i);
            if(*p!=c)changed|=1;
            if(q[2]!=255-alpha||q[3]!=alpha)changed|=2;
            *p=c;q[2]=255-alpha;q[3]=alpha;
        }
    }
    return changed;
}
