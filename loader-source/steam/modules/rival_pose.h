/* Output is the game's 4x4 BC7 layout. Match the editor's mode-6 fit,
 * including endpoint parity and the three-bit anchor at pixel zero. */
typedef struct {uint8_t c[4];} RhRgba;
static unsigned rh_error(RhRgba p,RhRgba q){
    unsigned sum=0;
    for(unsigned i=0;i<4;i++){int d=p.c[i]-q.c[i];sum+=d*d;}
    return sum;
}
static RhRgba rh_endpoint(const double *v){
    RhRgba chosen={0};
    double best=1e20;
    for(int bit=0;bit<=1;bit++){
        RhRgba candidate;
        double err=((v[3]<0.5&&bit)||(v[3]>254.5&&!bit))?1e6:0.0;
        for(unsigned c=0;c<4;c++){
            double half=(v[c]-bit)*0.5;
            int n=(int)half;
            if(half-n>0.5||(half-n==0.5&&(n&1)))n++;
            candidate.c[c]=2*(n>127?127:n)+bit;
            double d=candidate.c[c]-v[c];err+=d*d;
        }
        if(err<best||(err==best&&memcmp(candidate.c,chosen.c,4)<0)){
            best=err;chosen=candidate;
        }
    }
    return chosen;
}
static void rh_encode_block(uint8_t *out,const RhRgba *pixels,unsigned width){
    static const unsigned weights[]={0,4,9,13,17,21,26,30,34,38,43,47,51,55,60,64};
    RhRgba p[16],ends[2],fit[2];
    for(unsigned j=0;j<4;j++)memcpy(p+4*j,pixels+j*width,4*sizeof *p);
    double v[2][4];
    RhRgba ref=p[0];
    for(unsigned k=0;k<2;k++){
        unsigned max=0,at=0;
        for(unsigned i=0;i<16;i++){
            unsigned d=rh_error(p[i],ref);
            if(d>max){max=d;at=i;}
        }
        ref=p[at];
        for(unsigned c=0;c<4;c++)v[k][c]=ref.c[c];
        if(!max&&!memcmp(p,&(RhRgba){0},4)){
            memset(out,0,16);out[0]=64;return;
        }
    }
    unsigned best=~0u,selected[16];
    for(unsigned pass=0;pass<4;pass++){
        ends[0]=rh_endpoint(v[0]);ends[1]=rh_endpoint(v[1]);
        RhRgba lut[16];
        for(unsigned i=0;i<16;i++)for(unsigned c=0;c<4;c++)
            lut[i].c[c]=((64-weights[i])*ends[0].c[c]+weights[i]*ends[1].c[c]+32)/64;
        unsigned error=0,indices[16];
        double aa=0,bb=0,ab=0,xa[4]={0},xb[4]={0};
        for(unsigned i=0;i<16;i++){
            unsigned idx=0,min=~0u;
            for(unsigned t=0;t<16;t++){
                unsigned d=rh_error(p[i],lut[t]);
                if(d<min){min=d;idx=t;if(!d)break;}
            }
            error+=min;indices[i]=idx;
            double b=weights[idx]/64.0,a=1-b;
            aa+=a*a;bb+=b*b;ab+=a*b;
            for(unsigned c=0;c<4;c++){xa[c]+=a*p[i].c[c];xb[c]+=b*p[i].c[c];}
        }
        if(error<best){
            best=error;memcpy(selected,indices,sizeof indices);memcpy(fit,ends,sizeof fit);
        }
        double det=aa*bb-ab*ab;
        if(!error||det<1e-8)break;
        for(unsigned c=0;c<4;c++){
            double a=(bb*xa[c]-ab*xb[c])/det,b=(aa*xb[c]-ab*xa[c])/det;
            v[0][c]=a<0?0:a>255?255:a;v[1][c]=b<0?0:b>255?255:b;
        }
    }
    unsigned flip=selected[0]>=8,shift=7;
    uint64_t lo=64,hi=fit[1-flip].c[0]&1;
    for(unsigned c=0;c<4;c++)for(unsigned e=0;e<2;e++,shift+=7)
        lo|=(uint64_t)(fit[e^flip].c[c]>>1)<<shift;
    lo|=(uint64_t)(fit[flip].c[0]&1)<<63;
    for(unsigned i=0;i<16;i++)hi|=(uint64_t)(flip?15-selected[i]:selected[i])<<(i?4*i:1);
    memcpy(out,&lo,8);memcpy(out+8,&hi,8);
}

typedef struct {RhSlice pixels;unsigned w,h,bits;} RhSheet;
static int rh_read_sheet(RhSlice pack,RhSheet *sheet){
    RhSlice body=rh_pack_entry(rh_pack_entry(pack,0),0);
    if(body.n<24)return 0;
    size_t start=16u+(size_t)rv_u32(body.p+20);
    RhSlice tex=rh_part(body,start,26);
    if(!tex.n)return 0;
    sheet->w=rv_u16(tex.p+20);sheet->h=rv_u16(tex.p+22);sheet->bits=rv_u16(tex.p+24);
    sheet->pixels=rh_part(body,start+rv_u32(tex.p+8),rv_u32(tex.p+4));
    return (sheet->bits==4||sheet->bits==8)&&sheet->w&&sheet->h&&
           sheet->pixels.n*8>=(size_t)sheet->w*sheet->h*sheet->bits;
}
static int rh_make_pose(uint8_t *out,RhSheet sheet,RhSlice bank,const uint8_t *palette,
                        unsigned width,unsigned phase){
    static const uint8_t seq[2][4]={{2,0,1,14},{1,0,2,14}};
    static RhRgba image[136*144];
    static uint8_t indices[136*144];
    unsigned frame=seq[width==136][phase];
    if(bank.n<12)return 0;
    RhSlice frames=rh_part(bank,rv_u32(bank.p+8),8+4*frame);
    if(!frames.n||frame>=rv_u32(frames.p))return 0;
    size_t at=rv_u32(frames.p+4+4*frame);
    if(at+6>bank.n||bank.p[at])return 0;
    unsigned count=bank.p[at+1];
    RhSlice cells=rh_part(bank,at+6,12*count);
    if(!cells.n)return 0;
    int top=32768;
    for(unsigned i=0;i<count;i++){
        const uint8_t *cell=cells.p+12*i;
        int y=(int16_t)rv_u16(cell+2);
        if(rv_u16(cell+4)&&rv_u16(cell+6)&&y<top)top=y;
    }
    if(top==32768)return 0;
    memset(indices,0,width*144);
    for(unsigned i=0;i<count;i++){
        const uint8_t *cell=cells.p+12*i;
        int x=(int16_t)rv_u16(cell),y=(int16_t)rv_u16(cell+2);
        int cw=rv_u16(cell+4),ch=rv_u16(cell+6);
        unsigned u=rv_u16(cell+8),v=rv_u16(cell+10);
        if(!cw||!ch)continue;
        if(u+cw>sheet.w||v+ch>sheet.h)return 0;
        for(int cy=0;cy<ch;cy++){
            unsigned dy=8+y+cy-top;
            if(dy>=144)continue;
            int right=(int)(width/2)-x-1;
            for(int cx=right>=(int)width?right-(int)width+1:0;cx<cw&&cx<=right;cx++){
                size_t ix=(v+cy)*sheet.w+u+cx;
                uint8_t value=sheet.bits==8?sheet.pixels.p[ix]:(sheet.pixels.p[ix/2]>>(4*(ix&1)))&15;
                if(value)indices[dy*width+right-cx]=value;
            }
        }
    }
    memcpy(image,width==136?rh_shadow_large:rh_shadow_small,width*144*4);
    for(unsigned i=0;i<width*144;i++)if(indices[i]){
        const uint8_t *src=palette+indices[i]*4;
        uint8_t *dst=image[i].c;
        if(src[3]==255)memcpy(dst,src,4);
        else if(src[3]){
            unsigned a=src[3]*255,b=dst[3]*(255-src[3]);
            for(unsigned c=0;c<3;c++)dst[c]=(src[c]*a+dst[c]*b+(a+b)/2)/(a+b);
            dst[3]=(a+b+127)/255;
        }
    }
    for(unsigned y=0;y<144;y+=4)for(unsigned x=0;x<width;x+=4)
        rh_encode_block(out+y*width+x*4,image+y*width+x,width);
    return 1;
}

/* Two full parties cover a page turn. No file access from the draw hook. */
typedef struct {
    unsigned actor,colour,valid;
    uint8_t poses[4][136*144];
} RhCachedActor;
static RhCachedActor rh_party[6];
static unsigned rh_replace;
static void rh_release_art(void){
    for(unsigned i=0;i<RH_LEN(rh_party);i++)rh_party[i].actor=0;
    rh_replace=0;rh_frames.state=0;rh_frames.size=0;
}
/* family: the kind of body, which has its own list of poses. People are 0 and take less room. */
static unsigned rh_wide(unsigned family){return family?136:84;}
static const uint8_t *rh_body(unsigned actor,unsigned family,unsigned colour,unsigned phase){
    if(!actor||phase>=4||!rh_get_frames()||colour>=rh_frames.colours)return NULL;
    unsigned width=rh_wide(family);
    for(unsigned i=0;i<RH_LEN(rh_party);i++){
        RhCachedActor *a=rh_party+i;
        if(a->actor==actor&&a->colour==colour)return a->valid&(1u<<phase)?a->poses[phase]:NULL;
    }
    RhCachedActor *a=&rh_party[rh_replace++%RH_LEN(rh_party)];
    a->actor=actor;a->colour=colour;a->valid=0;
    RhSlice bank=rh_pack_entry((RhSlice){rh_frames.banks,rh_frames.size},family);
    uint8_t *raw=rh_native_pack(20,actor);
    RhSheet sheet;
    if(bank.n&&rh_read_sheet(rh_view_pack(raw),&sheet))
        for(unsigned i=0;i<4;i++)if(rh_make_pose(a->poses[i],sheet,bank,rh_frames.palettes[colour],width,i))
            a->valid|=1u<<i;
    rh_native_release(raw);
    if(!(a->valid&(1u<<phase)))mm_log("Warren Report: sprite unavailable.\r\n");
    return a->valid&(1u<<phase)?a->poses[phase]:NULL;
}
static const uint8_t *rh_sprite(unsigned actor,unsigned colour,unsigned phase,unsigned width){
    static const uint8_t banks[256]={[24]=7,[26]=8,[36]=2,[37]=1,[38]=3,[39]=1,[40]=1,
        [41]=1,[42]=4,[43]=5,[52]=8,[53]=8,[54]=8,[55]=8,[57]=7,[63]=9,[92]=6};
    if(!actor||actor>=RH_LEN(banks)||colour>=RH_COLOURS||width!=rh_wide(banks[actor]))return NULL;
    return rh_body(actor,banks[actor],colour,phase);
}
