#include <assert.h>
#include <stdio.h>
#include <limits.h>
#include "../fonte/filter.h"
static unsigned edge(Button *b,int p,unsigned t,unsigned gap){return buttonEdge(b,p,t,t,gap,0,35);}
static unsigned click(Button *b,unsigned t,unsigned gap){
    unsigned d=edge(b,1,t,gap),u=edge(b,0,t+10,gap);
    assert((d==CF_PASS)==(u==CF_PASS));return d==CF_PASS;
}
int main(void){
    Button b={0};unsigned count=0;
    count+=click(&b,1000,80);count+=click(&b,1050,80);
    count+=click(&b,1091,80);count+=click(&b,1140,80);
    assert(count==1);assert(click(&b,1260,80)==1);
    /* Exact silence boundary: a second deliberate click is accepted. */
    b=(Button){0};assert(click(&b,100,80)==1);assert(click(&b,190,80)==1);
    /* Endlessly chattering switches cannot extend the time limit forever. */
    b=(Button){0};assert(click(&b,1000,80)==1);
    for(unsigned t=1020;t<1250;t+=20)assert(!click(&b,t,80));
    assert(click(&b,1250,80)==1);
    /* Right button is independent; rollover preserves quiet semantics. */
    Button r={0};assert(click(&r,1250,80)==1);
    b=(Button){0};assert(click(&b,UINT_MAX-60,80)==1);
    assert(!click(&b,UINT_MAX-30,80));assert(!click(&b,20,80));
    assert(click(&b,120,80)==1);
    /* Long run of four-edge bursts, 1,000 cycles, no accumulated state drift. */
    b=(Button){0};unsigned accepted=0;
    for(unsigned i=0;i<100000;i++){
        unsigned t=i*1000u;
        accepted+=click(&b,t,80);accepted+=click(&b,t+50,80);
        accepted+=click(&b,t+91,80);accepted+=click(&b,t+140,80);
    }
    assert(accepted==100000);
    puts("Rajadas: 400000 pressoes simuladas, 100000 aceitas, 300000 bloqueadas; limites e rollover aprovados.");
}
