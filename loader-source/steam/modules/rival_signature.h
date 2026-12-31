/* Nameplate layout and game resource IDs. Copy whole 4x4 BC7 blocks so the page keeps
 * the native blend, scale and color. No user strings enter a file path. */
typedef struct {uint16_t actor,index,phase,w,h;uint32_t offset;} RhTile;
#include "rival_folio.inc"
typedef struct {uint16_t basis,job,actor,fixed,portraits[7];} RhArt;
static const RhArt rh_artists[]={
#include "rival_looks.inc"
};
static const RhArt *rh_art_for(RhLook a){
    /* An upgraded soldier is the same figure in colours of their own. */
    a.tid=(uint16_t)rv_base_body(a.tid);a.job=(uint8_t)rv_base_job(a.job);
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
/* Who is on row i of the list that is shown: the sprite, its colour, the portrait. actor 0: nobody.
 * army: the player's own soldiers, who also have portraits of their own (a Rush run, rush_book.h). */
typedef struct {uint16_t actor,portrait;uint8_t family,colour,down;} RwBody;
static RwBody rw_body[RH_CAP];
static int rw_army;
/* Only a deceased member of the player's Order has a wholly static plate.
 * A dead rival can still have living companions on the same plate. */
static int rw_fallen(unsigned row){
    return rw_army&&row<rw_total&&row<RH_CAP&&rw_body[row].down;
}
static void rh_bodies(void){
    memset(rw_body,0,sizeof rw_body);
    for(unsigned i=0;i<rh_count;i++){
        const RhLook a=rh_entries[rh_order[i]].look;
        const RhArt *art=rh_art_for(a);
        if(!art)continue;
        rw_body[i].actor=art->actor;
        rw_body[i].colour=rh_tile(art->actor,a.colour,0)?a.colour:art->fixed==255?0:art->fixed;
    }
}
static const RhTile *rh_face_for(unsigned index){
    if(index>=rh_count)return NULL;
    RhLook a=rh_entries[rh_order[index]].look;
    const RhArt *art=rh_art_for(a);
    if(!art)return NULL;
    if(rv_elite(a.tid,a.job)){
        /* The portrait of an upgraded class: the game's own table of classes names it. */
        static RhTile own;
        EsTable people=es_table(0xd68340,84),jobs=es_table(0xd68338,0x90);
        if(people.rows&&jobs.rows&&a.tid<people.count&&a.job<jobs.count){
            const unsigned id=rv_u16(jobs.rows+jobs.stride*a.job+(people.rows[people.stride*a.tid+3]?118:104));
            if(id&&id!=65535){own=(RhTile){.actor=0,.index=(uint16_t)id,.phase=2,.w=512,.h=512};return &own;}
        }
    }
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
    if(rw_fallen(i))frame=3; /* the same down pose as a fallen rival, including the texture name */
    memcpy(out,art+START,80);
    memset(out+52,0,24);
    snprintf((char*)out+52,24,"rh_plate_%03u_%u",i,frame);
    memcpy(out+80,art+START+80,16);
    for(unsigned step=16;step<2048*256;step*=2)memcpy(out+80+step,out+80,step);
    if(i>=rw_total)return;
    const RhEntry *r=rh_entries+rh_order[i];
    const RhTile *party[3]={0};
    const RwBody *own=rw_army?rw_body+i:NULL;
    const uint8_t *body=own?rh_body(own->actor,own->family,own->colour,frame):NULL;
    unsigned space=body?rh_wide(own->family)+8:0;
    for(unsigned j=0;j<3&&i<rh_count&&!own;j++){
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
    if(body)for(unsigned line=0;line<144;line+=4)
        memcpy(out+80+(line+96)*2048+x*4,body+line*rh_wide(own->family),4*rh_wide(own->family));
    for(unsigned j=0;j<3;j++)if(party[j]){
        rh_paste(out,art,party[j],x,96);
        x+=party[j]->w+8;
    }
}
