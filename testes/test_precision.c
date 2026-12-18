#include <assert.h>
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include "../fonte/precisao.h"
#include "../fonte/relogio.h"
#include "../fonte/filter.h"
int main(void){
    unsigned samples=0, suppressed=0;
    for(unsigned radius=1;radius<=8;radius++){
        /* Physical relative steps represented as screen candidates from
           last delivered position. This models one possible hook path. */
        for(unsigned dt=1;dt<=12;dt++){
            PrecisionFilter p={0};int x=0,y=0;
            precisionMove(&p,x,y,0,radius,0);
            unsigned rejected=0,streak=0;
            for(unsigned i=1;i<=4000;i++){
                int nx=x+(i%2?1:-1);
                int b=precisionMove(&p,nx,y,i*dt,radius,0);
                if(b){assert(++streak<=2);rejected++;}
                else {x=nx;streak=0;}
                assert(x>=-1 && x<=1);
                samples++;
            }
            assert(x==0 && rejected==2000);
            suppressed+=rejected;
            /* Directed one-pixel motion: first event and all following
               events pass, even after alternating noise. */
            for(unsigned i=4001;i<=5000;i++){
                int nx=x+1;
                if(i==4001){ /* reset after idle like a new gesture */
                    assert(!precisionMove(&p,x,y,i*dt+100,radius,1));
                }
                assert(!precisionMove(&p,nx,y,i*dt+100,radius,0));
                x=nx;samples++;
            }
            assert(x==1000);
            /* Held buttons or injected movement bypass stabilization. */
            for(unsigned i=0;i<100;i++)assert(!precisionMove(&p,x+(int)i,y,99999+i,radius,1));
        }
        PrecisionFilter p={0};
        assert(!precisionMove(&p,0,0,UINT_MAX-2,radius,0));
        assert(!precisionMove(&p,1,0,UINT_MAX-1,radius,0));
        assert(!precisionMove(&p,0,0,UINT_MAX,radius,0));
        assert(precisionMove(&p,1,0,0,radius,0));
        assert(!precisionMove(&p,0,0,5,radius,0)); /* zero not a mate */
        assert(precisionMove(&p,-1,0,6,radius,0));
        assert(!precisionMove(&p,1,0,7,radius,0)); /* next passes */
        assert(!precisionMove(&p,1,1,8,radius,0)); /* perpendicular */
        assert(!precisionMove(&p,INT_MAX,INT_MIN,9,radius,0));
        assert(!precisionMove(&p,INT_MIN,INT_MAX,10,radius,0));
        assert(!precisionMove(&p,INT_MIN+1,INT_MAX,100,radius,0));
    }
    /* Time conversion, wraparound and accurate debounce boundary. */
    assert(counterMillis(100,0,10000000)==100);
    assert(counterMillis(100,9999,10000000)==100);
    assert(counterMillis(100,10000,10000000)==101);
    assert(counterMillis(UINT_MAX-2,40000,10000000)==1);
    assert(counterMillis(100,315360000000000ULL,10000000)==31536000100ULL%4294967296ULL);
    assert(counterMillis(100,123,0)==100);
    Button b={0};
    assert(!filter(&b,1,counterMillis(100,0,10000000),50));
    assert(!filter(&b,0,counterMillis(100,100000,10000000),50));
    assert(filter(&b,1,counterMillis(100,590000,10000000),50));
    assert(filter(&b,0,counterMillis(100,600000,10000000),50));
    assert(!filter(&b,1,counterMillis(100,1100000,10000000),50));
    printf("Precisao: %u amostras; %u inversoes simetricas descartadas; sem deriva no modelo. Relogio e limites aprovados.\n",samples,suppressed);
}
