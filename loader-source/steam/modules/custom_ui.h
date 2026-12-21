#ifndef CV_ATLAS_H
#define CV_ATLAS_H
/* Starts are compiled from the walkable tiles of the installed maps. */
typedef struct {
    uint8_t risk,limit,gap,number,facing[2],pos[2][12][2];
} CvPair;
typedef struct {
    uint8_t limit,gap,step,facing[4],pos[4][12][2];
} CvFree;
typedef struct {
    uint16_t id;
    uint8_t w,h;
    CvPair pair;
    CvFree free[2];  /* three, four armies */
} CvArena;
enum { CV_MENU=0x71a1, CV_SETTINGS=0x71a2 };
#ifdef CUSTOM_VERSUS
#include "custom_atlas.inc"
enum { CV_MAPS=sizeof cv_maps/sizeof *cv_maps, CV_NODES=sizeof cv_nodes/sizeof *cv_nodes };
static const CvArena *cv_field(unsigned node) {
    if (!node || node>=CV_NODES) return NULL;
    for (unsigned i=0;i<CV_MAPS;i++) if (cv_maps[i].id==cv_nodes[node]) return &cv_maps[i];
    return NULL;
}
#endif
#endif
