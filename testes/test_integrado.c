#include <assert.h>
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include "../fonte/filter.h"
#include "../fonte/saude.h"
#define EDGE(b,p,t,g,d) buttonEdge(&(b),(p),(t),(t),(g),(d),35)
int main(void){
    unsigned n=0;
    for(unsigned gap=1;gap<=500;gap++){
        Button b={0},other={0};
        assert(EDGE(b,1,100,gap,0)==CF_PASS);
        assert(EDGE(b,1,101,gap,0)==CF_BLOCK);
        assert(EDGE(b,0,110,gap,0)==CF_PASS);
        assert(EDGE(b,0,111,gap,0)==CF_BLOCK);
        assert(EDGE(b,1,110+gap-1,gap,0)==CF_REPEAT);
        assert(EDGE(b,1,110+gap+1,gap,0)==CF_BLOCK); /* same rejected press */
        assert(EDGE(b,0,110+gap+2,gap,0)==CF_BLOCK);
        assert(EDGE(b,1,110+burstLimit(gap)+3,gap,0)==CF_PASS);
        assert(EDGE(other,1,110+burstLimit(gap)+3,gap,0)==CF_PASS);
        assert(EDGE(b,0,110+burstLimit(gap)+4,gap,0)==CF_PASS);
        assert(other.down);n+=11;
        b=(Button){0};
        assert(EDGE(b,1,100,gap,1)==CF_PASS);b.dragging=1;
        assert(EDGE(b,0,120,gap,1)==CF_DEFER);
        assert(!buttonDue(&b,154));assert(buttonDue(&b,155));
        assert(EDGE(b,1,154,gap,1)==CF_MERGE);
        assert(!b.pending && b.down);
        assert(EDGE(b,0,160,gap,1)==CF_DEFER);
        assert(EDGE(b,1,200,gap,1)==CF_LATE);
        assert(b.down && !b.pending);
        assert(EDGE(b,0,220,gap,1)==CF_RECOVER);
        assert(!b.down && b.cooldown && b.lastUp==220);
        assert(EDGE(b,1,220+gap,gap,1)==CF_PASS);b.dragging=1;
        assert(EDGE(b,0,221+gap,gap,1)==CF_DEFER);
        buttonFinished(&b,1);assert(!b.down && b.cooldown && b.lastUp==221+gap);
        assert(EDGE(b,1,221+2*gap,gap,1)==CF_PASS);
        b.dragging=1;assert(EDGE(b,0,230+2*gap,gap,1)==CF_DEFER);
        buttonFinished(&b,0);assert(b.recovering && b.down);
        assert(EDGE(b,1,300+2*gap,gap,1)==CF_REPEAT);
        assert(EDGE(b,0,301+2*gap,gap,1)==CF_RECOVER);
        assert(!b.recovering && !b.down);n+=20;
    }
    /* Exhaustively cover short malformed edge streams for both drag modes.
       Every delivered down has exactly one accepted up after synchronization. */
    for(unsigned seq=0;seq<65536;seq++)for(int drag=0;drag<2;drag++){
        Button b={0};b.known=1;int logical=0;
        for(unsigned i=0;i<16;i++){
            unsigned t=i*11;int press=(seq>>i)&1;
            if(buttonDue(&b,t)){buttonFinished(&b,1);assert(logical);logical=0;}
            if(b.down && (i%3==0))b.dragging=1;
            int r=EDGE(b,press,t,35,drag);
            if(r==CF_PASS){assert(press!=logical);logical=press;}
            assert(b.down==logical);assert(!(b.down&&b.ignored));assert(!b.pending||b.down);
            n++;
        }
    }
    HookHealth h={0};healthReset(&h,4);
    healthRaw(&h,4,100);healthRaw(&h,4,200);healthRaw(&h,4,250);
    assert(!healthCheck(&h,4,599));assert(healthCheck(&h,4,600));
    assert(!healthCheck(&h,5,601));healthRaw(&h,5,900);
    assert(!healthCheck(&h,5,2500));assert(!h.packets);
    healthRaw(&h,5,UINT_MAX-200);healthRaw(&h,5,UINT_MAX-100);healthRaw(&h,5,0);
    assert(healthCheck(&h,5,300));n+=6;
    printf("%u passos de integracao/estado e saude aprovados.\n",n);
}
