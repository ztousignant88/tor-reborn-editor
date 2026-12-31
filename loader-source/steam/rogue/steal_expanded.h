#ifndef STEAL_EXPANDED_H
#define STEAL_EXPANDED_H
#include "steal_state.h"
#include "trap_set.h"

/* A native suspend still has exactly thirty characters. The original Steal
 * channel is unchanged. If any extra actor was robbed, store 32 x 6 bits in
 * the existing 210-byte trap channel. A registered unit ID is below 280,
 * active traps have nonzero damage and their own side always knows them.
 * Thus each valid trap needs just 48 bits, leaving 24 bytes for Steal.
 * Restore the original TRPS layout before invoking the existing validator. */
_Static_assert(TRAP_CAPACITY==24 && TRAP_SET_WIRE_SIZE==210 && STEAL_ACTORS==62,
               "Review the combined suspend layout when capacities change");
static inline int steal_pack_extra(uint8_t *wire,int traps,const StealSnapshot *p){
    uint8_t out[TRAP_SET_WIRE_SIZE]={0};
    for(unsigned i=0;i<32;++i){
        unsigned a=i+30, bits=(p->loot[a]&15u)|(((p->gold>>a)&1u)<<4)|(((p->mask>>a)&1u)<<5);
        for(unsigned k=0;k<6;++k){unsigned bit=i*6+k;out[182+bit/8]|=(uint8_t)(((bits>>k)&1u)<<(bit%8));}
    }
    if(!memcmp(out+182,out,24))return 0;
    if(traps){
        if(memcmp(wire,"TRPS",4) || wire[4]!=1 || trap_get(wire+206,4)!=trap_crc(wire,206))return 0;
        memcpy(out,wire,38);
        for(unsigned i=0;i<24;++i){
            uint64_t v=trap_get(wire+38+i*7,7);
            if(!v)continue;
            unsigned owner=(unsigned)((v>>18)&32767),team=(unsigned)((v>>33)&1);
            unsigned known=(unsigned)((v>>34)&3);
            if(owner>=280 || !(known&(1u<<team)) || !(v>>42) || !(v&(UINT64_C(1)<<36)))return 0;
            uint64_t z=(v&0x3ffffu)|((uint64_t)owner<<18)|((uint64_t)team<<27)|
                       ((uint64_t)(known==3)<<28)|((v>>37)<<29);
            trap_put(out+38+i*6,z,6);
        }
    }
    memcpy(out,traps?"TRP2":"ST62",4);
    trap_put(out+206,trap_crc(out,206),4);
    memcpy(wire,out,sizeof(out));return 1;
}
static inline int steal_unpack_extra(uint8_t *wire,uint8_t extra[24]){
    int traps=!memcmp(wire,"TRP2",4);
    if((!traps && memcmp(wire,"ST62",4)) || trap_get(wire+206,4)!=trap_crc(wire,206))return 0;
    uint8_t out[TRAP_SET_WIRE_SIZE]={0};
    if(traps){
        memcpy(out,wire,38);memcpy(out,"TRPS",4);
        for(unsigned i=0;i<24;++i){
            uint64_t z=trap_get(wire+38+i*6,6);
            if(!z)continue;
            unsigned team=(unsigned)((z>>27)&1),known=(z&(UINT64_C(1)<<28))?3u:(1u<<team);
            if(((z>>18)&511)>=280 || !(z>>34))return 0;
            uint64_t v=(z&0x7ffffffu)|((uint64_t)team<<33)|((uint64_t)known<<34)|
                       (UINT64_C(1)<<36)|((z>>29)<<37);
            trap_put(out+38+i*7,v,7);
        }
        trap_put(out+206,trap_crc(out,206),4);
        TrapSet checked;if(!traps_decode_without_payment(&checked,out))return 0;
    }
    memcpy(extra,wire+182,24);memcpy(wire,out,sizeof(out));return 1;
}
static inline void steal_load_extra(StealSnapshot *p,const uint8_t extra[24]){
    for(unsigned i=0;i<32;++i){
        unsigned a=30+i,bits=0;
        for(unsigned k=0;k<6;++k){unsigned bit=i*6+k;bits|=((extra[bit/8]>>(bit%8))&1u)<<k;}
        p->loot[a]=(uint8_t)(bits&15u);
        if(bits&16)p->gold|=UINT64_C(1)<<a;
        if(bits&32)p->mask|=UINT64_C(1)<<a;
    }
}
#endif
