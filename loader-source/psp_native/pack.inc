static unsigned get32(const Px *s){uint32_t a;memcpy(&a,s,4);return a;}
static unsigned get16(const Px *s){return s[0]|(s[1]<<8);}
static void put32(Px *p,unsigned a){memcpy(p,&a,4);}
/* style NULL: an object, no trained character colours */
static int sheet(Px *s,unsigned n,const PfStyle *style,const PfCell *cells){
    if(n<32||get32(s+4)!=3)return -1;
    unsigned l=get32(s+8),m=get32(s+16);
    if(m>n-32||m<64||l>m-32||get32(s+l+20)>m-32-l)return -1;
    unsigned t=l+16+get32(s+l+20);
    if(t>m-32)return -1;
    Px *tex=s+t;unsigned size=get32(tex),ofs=get32(tex+8);
    unsigned w=get16(tex+20),h=get16(tex+22),q=get32(s+m+24);
    if(get16(tex+24)!=8||!w||!h||w>2048||h>2048||(w|h)&3||size>m-t||
       ofs>size||w*h>size-ofs||q>n-m||4*w*h>n-m-q)return -1;
    /* Only the catalogued primary body has this address. Loose cutscene
     * sheets use a style copy and keep their existing v4 behavior. */
    int status;
    if(style==&pf_style[PF_XL_ACTOR][0])status=xl_restore(tex+ofs,s+m+q,w/4,h/4);
    else status=style?restore(style,cells,tex+ofs,s+m+q,w/4,h/4):reduce(tex+ofs,s+m+q,w/4,h/4);
    if(status>0&&(status&1)&&ofs==48){
        uint64_t hash=0xcbf29ce484222325ULL;
        for(unsigned i=0;i<size;i++)if(i<32||i>=40)hash=(hash^tex[i])*0x100000001b3ULL;
        memcpy(tex+32,&hash,8);
    }
    return status;
}
static int expand(const Px *a,unsigned n,Px *b,unsigned size,int bits){
    unsigned p=16,k=0;
    while(k<size&&p<n){
        unsigned v=a[p++];
        if(v&128){
            if(p==n)return 0;
            v=((v&127)<<8)|a[p++];
            unsigned d=(v&((1u<<bits)-1))+1,r=3+(v>>bits);
            if(d>k||r>size-k)return 0;
            while(r--){b[k]=b[k-d];k++;}
        }else{
            if(v>n-p||v>size-k)return 0;
            memcpy(b+k,a+p,v);k+=v;p+=v;
        }
    }
    return k==size;
}
static unsigned hash3(const Px *a){return ((a[0]*65536u+a[1]*256u+a[2])*2654435761u)>>16;}
static int encode(const Px *a,int n,Px *out,int cap,int bits){
    int prev[1024],*heads=HeapAlloc(GetProcessHeap(),0,65536*sizeof(int));
    if(!heads)return 0;
    memset(heads,255,65536*sizeof(int));
    int p=0,i=16,literal=0,distanceLimit=1<<bits,lengthLimit=3+(32767>>bits),ok=0;
#define FLUSH() do{if(literal){if(i+1+literal>cap)goto done;out[i++]=literal;memcpy(out+i,a+p-literal,literal);i+=literal;literal=0;}}while(0)
    while(p<n){
        int best=0,dist=0,lim=lo(n-p,lengthLimit),old=hi(0,p-distanceLimit);
        if(lim>=3)for(int q=heads[hash3(a+p)];q>=old;q=prev[q&1023]){
            if(a[q+best]!=a[p+best]||memcmp(a+q,a+p,3))continue;
            int r=3;while(r<lim&&a[q+r]==a[p+r])r++;
            if(r>best){best=r;dist=p-q;if(r==lim)break;}
        }
        if(best){
            FLUSH();
            if(i+2>cap)goto done;
            int v=((best-3)<<bits)|(dist-1);
            out[i++]=128|(v>>8);out[i++]=v;
        }else{
            literal++;best=1;
        }
        for(int j=0;j<best;j++,p++)if(p+2<n){
            unsigned k=hash3(a+p);prev[p&1023]=heads[k];heads[k]=p;
        }
        if(literal==127)FLUSH();
    }
    FLUSH();
#undef FLUSH
    if(((i+15)&~15)!=cap)goto done;
    memset(out+i,0,cap-i);
    put32(out+4,i);put32(out+8,n);
    unsigned crc=~0u,table[256];
    for(unsigned j=0;j<256;j++){
        unsigned v=j;for(int r=0;r<8;r++)v=(v>>1)^((v&1)?0xedb88320:0);
        table[j]=v;
    }
    for(int j=0;j<n;j++)crc=(crc>>8)^table[(crc^a[j])&255];
    out[14]=(Px)~crc;ok=1;
done:
    HeapFree(GetProcessHeap(),0,heads);
    return ok;
}
int pf_rebuild(unsigned actor,const Px *src,unsigned length,Px *dst,unsigned expected){
    if(actor>=ARRAYSIZE(pf_style)||!src||!dst||length<64||expected<64||expected>32*1024*1024||
        !InitOnceExecuteOnce(&pf_init,init_model,NULL,NULL))return 0;
    unsigned a=get32(src+8),b=get32(src+12);
    if(a!=32||b<64||b>length-16||b>expected-16||get32(src+16)!=length)return 0;
    const Px *ash=src+b;
    unsigned size=get32(ash+8),bits=ash[13]&31;
    if(memcmp(ash,"ashg",4)||ash[12]!=2||bits<7||bits>9||!size||size>16*1024*1024)return 0;
    memcpy(dst,src,b+16);put32(dst+16,expected);
    const PfStyle *style=pf_style[actor];
    if(sheet(dst+a,b-a,style,pf_regions+style->first)<0)return 0;
    Px *raw=HeapAlloc(GetProcessHeap(),0,size);
    if(!raw)return 0;
    int ok=0;
    if(expand(ash,length-b,raw,size,bits)){
        int changed=sheet(raw,size,style+1,pf_regions+style[1].first);
        if(changed>0)ok=encode(raw,size,dst+b,expected-b,bits);
        else if(!changed&&length==expected){memcpy(dst+b,ash,length-b);ok=1;}
    }
    HeapFree(GetProcessHeap(),0,raw);
    return ok;
}
/* One loose sheet from a cutscene, in place. It has no fixed body layout,
 * so the caller passes the frame rectangles of its own sequence. */
int pf_sheet(int actor,Px *data,unsigned size,const PfCell *cells,unsigned count){
    if(actor>=(int)ARRAYSIZE(pf_style)||!data||(count&&!cells)||
        !InitOnceExecuteOnce(&pf_init,init_model,NULL,NULL))return -1;
    if(actor<0)return sheet(data,size,NULL,NULL);
    PfStyle style=pf_style[actor][0];
    style.count=count;
    return sheet(data,size,&style,cells);
}
