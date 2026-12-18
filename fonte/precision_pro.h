#ifndef CF_PRECISION_PRO_H
#define CF_PRECISION_PRO_H
/* Generalized small-reversal filter; never creates or replays motion.
   The signed sum of suppressed screen-space deltas ("debt") is kept
   within the configured radius. This bounds displacement discrepancy
   in a relative-candidate model within one uninterrupted filter epoch.
   It is not a physical HID displacement guarantee. */
typedef struct {
    int x,y,dx,dy,debtX,debtY;
    unsigned stamp,reversals,streak,rest;
    int ready;
} ProFilter;
static inline void proReset(ProFilter *p){*p=(ProFilter){0};}
static inline int proPass(ProFilter *p,int x,int y,unsigned t){
    p->x=x;p->y=y;p->stamp=t;p->ready=1;p->streak=0;return 0;
}
static inline int proMove(ProFilter *p,int x,int y,unsigned t,unsigned radius,int bypass){
    if(bypass || !p->ready || radius<1 || radius>8){
        proReset(p);return proPass(p,x,y,t);
    }
    long long dx=(long long)x-p->x,dy=(long long)y-p->y;
    if(!dx&&!dy)return 0; /* Does not extend reversal timing or debt. */
    unsigned elapsed=t-p->stamp;
    if(elapsed>24 || dx>(int)radius || dx<-(int)radius ||
       dy>(int)radius || dy<-(int)radius ||
       dx*dx+dy*dy>(int)(radius*radius)){
        /* Do not forget debt on ordinary inactivity or large movement:
           prevent accumulation of directional bias across gestures. */
        p->dx=p->dy=0;p->reversals=0;p->rest=0;
        return proPass(p,x,y,t);
    }
    int ix=(int)dx,iy=(int)dy;
    int dot=ix*p->dx+iy*p->dy;
    int norm=ix*ix+iy*iy,prevNorm=p->dx*p->dx+p->dy*p->dy;
    /* <=45 degrees from exact opposition: unequal magnitudes allowed.
       Both candidate vectors are bounded by radius <=8 before squaring. */
    int reverse=dot<0 && 2*dot*dot>=norm*prevNorm;
    p->dx=ix;p->dy=iy;p->stamp=t;
    if(!reverse){p->reversals=0;p->rest=0;return proPass(p,x,y,t);}
    if(p->reversals<3)++p->reversals;
    int bx=p->debtX+ix,by=p->debtY+iy;
    /* Never hold the first reversal, coherent movement, more than two
       consecutive nonzero candidates, or an unbalanced displacement
       outside the configured circular radius. */
    if(p->streak>=2){p->rest=1;return proPass(p,x,y,t);}
    if(p->rest){--p->rest;return proPass(p,x,y,t);}
    if(p->reversals<2 || bx*bx+by*by>(int)(radius*radius))
        return proPass(p,x,y,t);
    p->debtX=bx;p->debtY=by;++p->streak;
    return 1;
}
#endif
