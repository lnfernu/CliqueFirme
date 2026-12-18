#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <limits.h>
/* Original 1.9.1 comparator, byte-identical header; rename symbols only. */
#define AdaptivePro Adaptive191
#define adaptiveReset adaptive191Reset
#define adaptivePass adaptive191Pass
#define adaptiveMove adaptive191Move
#include "referencia/precision_adaptive_191.h"
#undef AdaptivePro
#undef adaptiveReset
#undef adaptivePass
#undef adaptiveMove
#undef CF_PRECISION_ADAPTIVE_H
#include "../fonte/precision_adaptive.h"
#include "../fonte/precision_pro.h"
#include "../fonte/calibracao.h"
#include "../fonte/relogio.h"
static uint32_t rng=12345678;
static unsigned rnd(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static unsigned compare(int mode,int irregular,unsigned dt,unsigned *travel){
    Fusion f={0};Adaptive191 a={0};AdaptivePro fixed={0};ProFilter p={0};
    int x=0,ideal=0;unsigned blocked=0;*travel=0;
    fusionMove(&f,0,0,0,2,0);adaptive191Move(&a,0,0,0,2,0);adaptiveMoveUs(&fixed,0,0,0,2,0);proMove(&p,0,0,0,2,0);
    int ds[4]={1,-2,2,-1};
    for(unsigned i=0;i<4000;i++){
        int d=irregular?ds[i%4]:(i%2?-1:1);unsigned us=(i+1)*dt;
        int b=mode==0?adaptive191Move(&a,x+d,0,us/1000,2,0):mode==1?proMove(&p,x+d,0,us/1000,2,0):mode==2?adaptiveMoveUs(&fixed,x+d,0,us,2,0):fusionMove(&f,x+d,0,us,2,0);
        ideal+=d;if(b)blocked++;else{x+=d;*travel+=abs(d);}
        if(mode==3){assert(ideal-x==f.debtX);assert(abs(ideal-x)<=2);}
    }
    assert(ideal==0);return blocked;
}
int main(void){
    for(int scenario=0;scenario<3;scenario++){
        unsigned result[4],travel[4];for(int mode=0;mode<4;mode++)result[mode]=compare(mode,scenario==0,scenario==2?125:16000,&travel[mode]);
        printf("cenario %d: 1.9.1=%u/%u Pro=%u/%u Adaptive corrigido=%u/%u Fusion=%u/%u (bloqueios/percurso)\n",scenario,result[0],travel[0],result[1],travel[1],result[2],travel[2],result[3],travel[3]);
        assert(result[3]>0);
        if(scenario==0){assert(result[0]==0 && travel[3]<travel[0] && travel[3]<=travel[1]+8);}
        if(scenario==2){assert(result[0]==0 && result[2]>1900 && result[3]>1900);}
        if(scenario==1)assert(result[3]>=1900);
    }
    unsigned samples=0;
    for(unsigned r=1;r<=8;r++){
        for(unsigned dt=125;dt<=24000;dt*=2){
            Fusion f={0};fusionMove(&f,0,0,0,r,0);
            for(unsigned i=1;i<=1000;i++)assert(!fusionMove(&f,(int)i,(int)i,i*dt,r,0));
            samples+=1000;
        }
        Fusion f={0};int x=0,y=0,ix=0,iy=0;unsigned long long t=0;unsigned streak=0;
        fusionMove(&f,x,y,t,r,0);
        for(unsigned i=0;i<150000;i++){
            t+=rnd()%30001;
            int dx=(int)(rnd()%17)-8,dy=(int)(rnd()%17)-8;ix+=dx;iy+=dy;
            if(fusionMove(&f,x+dx,y+dy,t,r,0)){assert(++streak<=2);}
            else{x+=dx;y+=dy;if(dx||dy)streak=0;}
            assert(ix-x==f.debtX && iy-y==f.debtY);
            assert(f.debtX*f.debtX+f.debtY*f.debtY<=(int)(r*r));
            samples++;
        }
        assert(!fusionMove(&f,INT_MIN,INT_MAX,t+1,r,0));
        assert(!fusionMove(&f,INT_MAX,INT_MIN,t+2,r,1));
        assert(!f.debtX&&!f.debtY);
    }
    Calibration c={0};int x=0;
    for(unsigned i=0;i<100;i++){x+=i%2?-1:1;calObserve(&c,0,x,0,8000ULL*i,0);}
    calPhase(&c);for(unsigned i=0;i<100;i++)calObserve(&c,1,(int)i,0,1000000ULL+i*8000,0);
    assert(calRecommend(&c)==1);
    calReset(&c);assert(calRecommend(&c)==0);
    for(unsigned i=0;i<100;i++){x+=i%2?-1:1;calObserve(&c,0,x,0,8000ULL*i,0);}
    calPhase(&c);for(unsigned i=0;i<100;i++){x+=i%2?-1:1;calObserve(&c,1,x,0,1000000ULL+i*8000,0);}
    assert(calRecommend(&c)==0); /* intentional reversing motion makes recommendation unsafe */
    assert(counterMicros(1250,10000000)==125);
    assert(counterMicros(10000,10000000)==1000);
    assert(counterMicros(0,0)==0);
    printf("Fusion: %u amostras; limites, calibracao insuficiente/segura/conflitante e QPC subms aprovados.\n",samples);
}
