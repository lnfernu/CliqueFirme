#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "../fonte/precisao.h"
#include "../fonte/precision_pro.h"

static uint32_t rng=0x8192abcd;
static unsigned random32(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static unsigned irregular(int mode,unsigned *travel){
    /* Zero-sum unequal oscillation at 16ms; models screen candidates
       relative to the delivered position, not actual sensor data. */
    int dx[]={1,-2,2,-1};unsigned rejected=0;
    int x=0,y=0,ideal=0;
    ProFilter pro={0};PrecisionFilter old={0};
    proMove(&pro,0,0,0,2,0);precisionMove(&old,0,0,0,2,0);
    *travel=0;
    for(unsigned i=0;i<4000;i++){
        int d=dx[i%4],nx=x+d;ideal+=d;
        int drop=mode?proMove(&pro,nx,y,(i+1)*16,2,0):precisionMove(&old,nx,y,(i+1)*16,2,0);
        if(drop)rejected++;
        else {x=nx;*travel+=(unsigned)abs(d);}
        if(mode){assert(ideal-x==pro.debtX);assert(abs(ideal-x)<=2);}
    }
    assert(ideal==0);
    return rejected;
}
int main(void){
    unsigned oldTravel,proTravel;
    unsigned old=irregular(0,&oldTravel),pro=irregular(1,&proTravel);
    printf("Oscilacao irregular: adaptativo %u/4000 descartes, percurso %u px; Pro %u/4000, percurso %u px.\n",old,oldTravel,pro,proTravel);
    assert(pro>old && proTravel<oldTravel);
    unsigned samples=0,blocked=0;
    for(unsigned radius=1;radius<=8;radius++){
        /* Exact symmetric jitter at several sampling intervals and 2D diagonal
           movement. Check preservation of the old balanced-pair behavior. */
        for(unsigned dt=1;dt<=24;dt++){
            ProFilter p={0};int x=0;
            proMove(&p,x,0,0,radius,0);
            unsigned rejected=0;
            for(unsigned i=1;i<=4000;i++){
                int nx=x+(i%2?1:-1);
                if(proMove(&p,nx,0,i*dt,radius,0))rejected++;
                else x=nx;
                assert(abs(x)<=1);
                samples++;
            }
            assert(rejected==2000 && x==0 && !p.debtX && !p.debtY);
            blocked+=rejected;
            for(unsigned i=0;i<1000;i++){
                int nx=x+1;
                assert(!proMove(&p,nx,0,(4001+i)*dt,radius,0));x=nx;samples++;
            }
        }
        ProFilter p={0};int x=0,y=0,idealX=0,idealY=0;
        unsigned t=UINT_MAX-300;
        proMove(&p,0,0,t,radius,0);
        unsigned streak=0;
        /* Random and near-reversing 2D displacements, including zero samples,
           pauses, fine movements, large steps and wrap-around. */
        for(unsigned i=0;i<200000;i++){
            t+=random32()%31;
            int dx=(int)(random32()%17)-8,dy=(int)(random32()%17)-8;
            int nx=x+dx,ny=y+dy;
            idealX+=dx;idealY+=dy;
            int drop=proMove(&p,nx,ny,t,radius,0);
            if(drop){
                assert(++streak<=2);
                assert(dx*dx+dy*dy<=(int)(radius*radius));
                blocked++;
            }else{
                x=nx;y=ny;
                if(dx||dy)streak=0;
            }
            assert(idealX-x==p.debtX && idealY-y==p.debtY);
            assert(p.debtX*p.debtX+p.debtY*p.debtY<=(int)(radius*radius));
            samples++;
        }
        /* Bypass resets epoch and never suppresses; extreme coordinates
           must pass without signed overflow. */
        assert(!proMove(&p,INT_MAX,INT_MIN,t+1,radius,1));
        assert(!p.debtX&&!p.debtY);
        assert(!proMove(&p,INT_MIN,INT_MAX,t+2,radius,0));
        for(unsigned i=0;i<20;i++)assert(!proMove(&p,(int)i,(int)i,t+3+i,radius,1));
    }
    printf("Pro: %u amostras, %u descartes; limite do desvio, movimentos dirigidos, bypass e rollover aprovados.\n",samples,blocked);
}
