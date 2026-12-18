#ifndef CF_FUSION_H
#define CF_FUSION_H
/* Constant-space, causal, conservative screen-space filter. No replay.
   The debt bound applies only to the relative-candidate model per epoch. */
typedef struct {
    int x,y,dx,dy,debtX,debtY,ready;
    unsigned confidence,streak,rest,interval;
    unsigned long long stamp;
} Fusion;
static inline void fusionReset(Fusion *p){*p=(Fusion){0};}
static inline int fusionPass(Fusion *p,int x,int y){p->x=x;p->y=y;p->streak=0;return 0;}
static inline int fusionMove(Fusion *p,int x,int y,unsigned long long t,unsigned r,int bypass){
    if(bypass || !p->ready || r<1 || r>8){fusionReset(p);p->ready=1;p->stamp=t;return fusionPass(p,x,y);}
    long long dx=(long long)x-p->x,dy=(long long)y-p->y;
    if(!dx&&!dy)return 0;
    unsigned long long dt=t-p->stamp;p->stamp=t;
    if(dt>24000 || dx>(int)r || dx<-(int)r || dy>(int)r || dy<-(int)r || dx*dx+dy*dy>(int)(r*r)){
        p->dx=p->dy=0;p->confidence=p->interval=p->rest=0;return fusionPass(p,x,y);
    }
    int ix=(int)dx,iy=(int)dy,dot=ix*p->dx+iy*p->dy;
    int norm=ix*ix+iy*iy,prev=p->dx*p->dx+p->dy*p->dy;
    int reverse=dot<0 && 2*dot*dot>=norm*prev;
    p->dx=ix;p->dy=iy;
    if(!reverse){p->confidence=p->rest=0;p->interval=(unsigned)dt;return fusionPass(p,x,y);}
    /* Regular timing increases confidence, but unequal/irregular reversals
       still accumulate evidence. Never treat equal timestamps as cadence. */
    unsigned d=(unsigned)dt, diff=d>p->interval?d-p->interval:p->interval-d;
    int regular=d && p->interval && diff<=p->interval/4+125;
    unsigned evidence=regular?2:1;
    if(p->confidence+evidence>8)p->confidence=8;else p->confidence+=evidence;
    if(d)p->interval=p->interval?(3*p->interval+d+2)/4:d;
    int bx=p->debtX+ix,by=p->debtY+iy;
    if(p->streak>=2){p->rest=1;return fusionPass(p,x,y);}
    if(p->rest){--p->rest;return fusionPass(p,x,y);}
    if(p->confidence<4 || bx*bx+by*by>(int)(r*r))return fusionPass(p,x,y);
    p->debtX=bx;p->debtY=by;++p->streak;return 1;
}
#endif
