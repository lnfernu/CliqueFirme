#ifndef CF_PRECISION_ADAPTIVE_H
#define CF_PRECISION_ADAPTIVE_H
/* Conservative opt-in profile. Regular alternating small candidates are
   evidence of oscillation, not proof of noise. No replay or waiting. */
typedef struct {
    int x,y,dx,dy,debtX,debtY,ready;
    unsigned stamp,interval,confidence,streak,rest;
} AdaptivePro;
static inline void adaptiveReset(AdaptivePro *p){*p=(AdaptivePro){0};}
static inline int adaptivePass(AdaptivePro *p,int x,int y){p->x=x;p->y=y;p->streak=0;return 0;}
static inline int adaptiveMove(AdaptivePro *p,int x,int y,unsigned t,unsigned r,int bypass){
    if(bypass || !p->ready || r<1 || r>8){adaptiveReset(p);p->ready=1;p->stamp=t;return adaptivePass(p,x,y);}
    long long dx=(long long)x-p->x,dy=(long long)y-p->y;
    unsigned dt=t-p->stamp;
    if(!dx&&!dy)return 0;
    p->stamp=t;
    if(!dt || dt>24 || dx>(int)r || dx<-(int)r || dy>(int)r || dy<-(int)r || dx*dx+dy*dy>(int)(r*r)){
        p->confidence=p->interval=p->rest=0;p->dx=p->dy=0;return adaptivePass(p,x,y);
    }
    int ix=(int)dx,iy=(int)dy;
    int reverse=ix==-p->dx && iy==-p->dy;
    unsigned tolerance=p->interval/4+1;
    unsigned diff=dt>p->interval?dt-p->interval:p->interval-dt;
    p->dx=ix;p->dy=iy;
    if(!reverse || (p->interval && diff>tolerance)){
        p->confidence=p->rest=0;p->interval=dt;return adaptivePass(p,x,y);
    }
    p->interval=(3*p->interval+dt+2)/4;
    if(p->confidence<8)++p->confidence;
    int bx=p->debtX+ix,by=p->debtY+iy;
    if(p->streak>=2){p->rest=1;return adaptivePass(p,x,y);}
    if(p->rest){--p->rest;return adaptivePass(p,x,y);}
    if(p->confidence<6 || bx*bx+by*by>(int)(r*r))return adaptivePass(p,x,y);
    p->debtX=bx;p->debtY=by;++p->streak;return 1;
}
#endif
