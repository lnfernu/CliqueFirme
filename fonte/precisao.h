#ifndef CF_PRECISAO_H
#define CF_PRECISAO_H
/* Screen-space filter. No synthetic positions, acceleration or cursor warp.
   Suppress only repeated, equal and opposite small movements. Pairing the
   two discarded deltas reduces directional bias for symmetric oscillation.
   This is a heuristic, not a reconstruction of raw sensor counts. */
typedef struct {
    int x,y,dx,dy;
    unsigned stamp,reversals,held;
    int ready;
} PrecisionFilter;
static inline void precisionReset(PrecisionFilter *p){*p=(PrecisionFilter){0};}
static inline int precisionAccept(PrecisionFilter *p,int x,int y,unsigned t){
    precisionReset(p);p->x=x;p->y=y;p->stamp=t;p->ready=1;return 0;
}
static inline int precisionMove(PrecisionFilter *p,int x,int y,unsigned t,unsigned radius,int bypass){
    if(bypass || !p->ready || radius<1 || radius>8)
        return precisionAccept(p,x,y,t);
    long long dx=(long long)x-p->x,dy=(long long)y-p->y;
    if(dx==0 && dy==0)return 0; /* Zero samples cannot extend a pair. */
    unsigned elapsed=t-p->stamp;
    if(elapsed>12 || dx>(int)radius || dx<-(int)radius ||
       dy>(int)radius || dy<-(int)radius ||
       dx*dx+dy*dy>(int)(radius*radius))
        return precisionAccept(p,x,y,t);
    int ix=(int)dx,iy=(int)dy;
    int reverse=(ix==-p->dx && iy==-p->dy);
    p->stamp=t;p->dx=ix;p->dy=iy;
    /* Following a suppressed pair, pass at least two new candidates
       before recognizing another oscillation. If its mate fails to arrive,
       abandon the pair and immediately pass the next different motion. */
    if(p->held==1 && reverse){p->held=2;return 1;}
    if(p->held || !reverse){
        p->reversals=0;p->held=0;p->x=x;p->y=y;return 0;
    }
    if(++p->reversals>=2){p->held=1;return 1;}
    p->x=x;p->y=y;return 0;
}
#endif
