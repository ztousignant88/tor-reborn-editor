/* Use the same collision solver and trace object as ranged targeting. Keep
 * this scratch trace private. The global preview belongs to native actions. */
typedef struct { _Alignas(16) uint8_t bytes[0xd0]; } LiftTrace;
static int lt_same_square(uint32_t pos,const float *point) {
    unsigned x=pos&31,z=pos>>16;
    return point[0]>=x && point[0]<x+1 && point[2]>=z && point[2]<z+1;
}
/* Void terrain need not stop a projectile. A passenger can enter the pit
 * only if the descending arc crosses that square at its surface BEFORE
 * the first obstruction. Clip the native preview there in that case. */
static int lt_pit_entry(uint8_t *trace,uint32_t pos) {
    float start[4],delta[4],goal[4],time,speed,gravity;
    memcpy(start,trace,16);memcpy(delta,trace+0x50,16);memcpy(goal,trace+0x40,16);
    memcpy(&time,trace+0x94,4);memcpy(&speed,trace+0x84,4);memcpy(&gravity,trace+0x90,4);
    if (!(time>0 && gravity>0 && lt_same_square(pos,goal))) return 0;
    float lo=speed>0 ? speed/gravity : 0,hi=time;
    if (lo>=time || start[1]+lo*(speed-.5f*gravity*lo)<goal[1] ||
        start[1]+time*(speed-.5f*gravity*time)>goal[1]) return 0;
    for (unsigned i=0;i<18;i++) {
        float t=(lo+hi)*.5f;
        if (start[1]+t*(speed-.5f*gravity*t)>goal[1]) lo=t; else hi=t;
    }
    float f=hi/time;
    delta[0]*=f;delta[1]=goal[1]-start[1];delta[2]*=f;
    goal[0]=start[0]+delta[0];goal[2]=start[2]+delta[2];
    if (!lt_same_square(pos,goal)) return 0;
    memcpy(trace+0x30,goal,16);memcpy(trace+0x50,delta,16);memcpy(trace+0x94,&hi,4);
    return 1;
}
static int lt_destination(LiftPair *p,uint32_t pos,LiftTrace *path) {
    uint8_t *actor=p->carrier,*trace=path->bytes;
    /* The shortbow's class, subtype and multipliers, using Throw range. */
    struct {uint32_t type,range,subtype;float gravity,speed;} bow={1,lt_range(actor),0,3.0f,1.0f};
    _Alignas(16) uint8_t args[0x60]={0},impact[0x30]={0};
    ((void *(*)(void *,void *,uint32_t,void *,uint32_t,unsigned,void *,void *))LT_ENGINE(0x3a7120))
        (args,lt.battle,pos,actor,lt_pos(actor),0,&bow,trace);
    ((void *(*)(void *,void *))LT_ENGINE(0x3a5990))(impact,args);
    uint8_t *c=lt_cell(pos);
    if (rv_ptr(c) || rv_ptr(c+8)) return 0;
    float point[4];memcpy(point,impact+16,16);
    int kind=lt_terrain(pos);
    int direct=impact[0x24] && !rv_ptr(impact) && lt_same_square(pos,point);
    if (kind==LT_PIT) return direct || lt_pit_entry(trace,pos);
    return direct && kind==LT_SAFE && lt_ground(p->rider,pos);
}
