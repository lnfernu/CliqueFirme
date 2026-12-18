#ifndef CF_CALIBRACAO_H
#define CF_CALIBRACAO_H
#include "fusion.h"
/* Shadow trial on consecutive delivered coordinates with pointer suppression
   disabled. No movement coordinates are retained outside this state. */
typedef struct {
    Fusion shadow[8];
    unsigned seen[2],blocked[2][8];
    int x,y,ready;
} Calibration;
static inline void calReset(Calibration *c){*c=(Calibration){0};}
static inline void calPhase(Calibration *c){c->ready=0;for(int i=0;i<8;i++)fusionReset(&c->shadow[i]);}
static inline void calObserve(Calibration *c,unsigned phase,int x,int y,unsigned long long us,int bypass){
    if(phase>1)return;
    if(bypass){calPhase(c);return;}
    if(!c->ready){c->x=x;c->y=y;c->ready=1;for(int i=0;i<8;i++)fusionMove(&c->shadow[i],0,0,us,i+1,0);return;}
    long long dx=(long long)x-c->x,dy=(long long)y-c->y;c->x=x;c->y=y;
    if(!dx&&!dy)return;
    if(dx>10000||dx<-10000||dy>10000||dy<-10000){calPhase(c);return;}
    if(c->seen[phase]>=1000000)return;
    ++c->seen[phase];
    for(unsigned i=0;i<8;i++){
        Fusion *f=&c->shadow[i];
        if(fusionMove(f,(int)dx,(int)dy,us,i+1,0))++c->blocked[phase][i];
        f->x=f->y=0; /* next delta is relative, irrespective of decision */
    }
}
static inline unsigned calRecommend(const Calibration *c){
    if(c->seen[0]<8 || c->seen[1]<30)return 0;
    unsigned best=0;
    for(unsigned i=0;i<8;i++)if(c->blocked[1][i]*100u<=c->seen[1]*2u && c->blocked[0][i]>best)best=c->blocked[0][i];
    if(best<4)return 0;
    for(unsigned i=0;i<8;i++)if(c->blocked[1][i]*100u<=c->seen[1]*2u && c->blocked[0][i]*5u>=best*4u)return i+1;
    return 0;
}
#endif
