/* Nameplate layout and game resource IDs. Copy whole 4x4 BC7 blocks so the page keeps
 * the native blend, scale and color. No user strings enter a file path. */
typedef struct {uint16_t actor,index,phase,w,h;uint32_t offset;} RhTile;
#include "rival_folio.inc"
typedef struct {uint16_t basis,job,actor,fixed,portraits[7];} RhArt;
static const RhArt rh_artists[]={
#include "rival_looks.inc"
};
static const RhArt *rh_art_for(RhLook a){
    unsigned b=a.tid>=167&&a.tid<211?167+4*((a.tid-167)/4):rh_female(a.tid);
    unsigned j=b>1?0:a.job;
    for(unsigned i=0;i<RH_LEN(rh_artists);i++)
        if(rh_artists[i].basis==b&&rh_artists[i].job==j)return rh_artists+i;
    return NULL;
}
static const RhTile *rh_tile(unsigned actor,unsigned code,unsigned frame){
    for(unsigned i=0;i<RH_LEN(rh_tiles);i++){
        const RhTile *t=rh_tiles+i;
        if(t->actor==actor&&t->index==code&&t->phase==frame)return t;
    }
    return NULL;
}
static const RhTile *rh_face_for(unsigned index){
    if(index>=rh_count)return NULL;
    RhLook a=rh_entries[rh_order[index]].look;
    const RhArt *art=rh_art_for(a);
    if(!art)return NULL;
    unsigned c=a.colour<7?a.colour:0;
    const RhTile *bust=rh_tile(0,art->portraits[c],2);
    return bust?bust:rh_tile(0,art->portraits[0],2);
}
static int rh_shown(const RhPet *pet){
    return pet->kind&&(pet->state==RV_TOGETHER||(pet->state==RV_SLAIN&&rv_mortal_kin(pet->kind)));
}
static void rh_paste(uint8_t *out,const uint8_t *art,const RhTile *tile,unsigned x,unsigned y){
    if(!tile||x>2048||y>256||tile->w>2048-x||tile->h>256-y||((x|y|tile->w|tile->h)&3))return;
    const uint8_t *pixels;
    if(tile->actor){
        pixels=rh_sprite(tile->actor,tile->index,tile->phase,tile->w);
        if(!pixels||tile->h!=144)return;
    }else{
        if(tile->offset+(size_t)tile->w*tile->h>sizeof rw_art)return;
        pixels=art+tile->offset;
    }
    for(unsigned line=0;line<tile->h;line+=4)
        memcpy(out+80+(line+y)*2048+x*4,pixels+line*tile->w,4*tile->w);
}
static unsigned rh_letter(const unsigned char **s){
    unsigned c=*(*s)++;
    if(c>=128){
        unsigned b=**s;
        while((**s&0xc0)==0x80)(*s)++;
        if(c==0xc3&&b>=128&&b<=191){
            static const char latin[]="AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPS";
            return latin[b%32];
        }
        return '?';
    }
    return c>='a'&&c<='z'?c-32:c;
}
static void rh_plate_image(uint8_t *out,const uint8_t *art,unsigned i,unsigned frame){
    enum {START=4176+10992};
    memcpy(out,art+START,80);
    memset(out+52,0,24);
    snprintf((char*)out+52,24,"rh_plate_%03u_%u",i,frame);
    memcpy(out+80,art+START+80,16);
    for(unsigned step=16;step<2048*256;step*=2)memcpy(out+80+step,out+80,step);
    if(i>=rw_total)return;
    const RhEntry *r=rh_entries+rh_order[i];
    const RhTile *party[3]={0};
    unsigned space=0;
    for(unsigned j=0;j<3&&i<rh_count;j++){
        const RhPet *b=j?r->pets+j-1:NULL;
        if(b&&!rh_shown(b))continue;
        RhLook a=b?b->look:r->look;
        const RhArt *artwork=rh_art_for(a);
        if(!artwork)continue;
        unsigned phase=(b?b->state==RV_SLAIN:rh_downed(r))?3:frame;
        const RhTile *tile=rh_tile(artwork->actor,a.colour,phase);
        if(!tile)tile=rh_tile(artwork->actor,artwork->fixed==255?0:artwork->fixed,phase);
        if(tile){party[j]=tile;space+=tile->w+8;}
    }
    const unsigned char *s=(const unsigned char*)rw_book[i].name;
    unsigned x=760,initial=1,limit=1776-space-36;
    while(*s){
        unsigned letter=rh_letter(&s);
        if(letter==' '){initial=1;x+=20;continue;}
        const RhTile *glyph=rh_tile(0,letter,initial);
        if(!glyph)glyph=rh_tile(0,'?',initial);
        if(!glyph)break;
        if(x+glyph->w+(*s?24:0)>limit){
            rh_paste(out,art,rh_tile(0,'.',0),x,124);break;
        }
        rh_paste(out,art,glyph,x,124);
        x+=glyph->w-4;
        initial=letter=='-';
    }
    x+=56;
    for(unsigned j=0;j<3;j++)if(party[j]){
        rh_paste(out,art,party[j],x,96);
        x+=party[j]->w+8;
    }
}
