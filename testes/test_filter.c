#include <assert.h>
#include <stdio.h>
#include <limits.h>
#include "../fonte/filter.h"
int main(void){
    unsigned cases=0;
    for(unsigned gap=1;gap<=500;gap++){
        Button b={0};
        assert(filter(&b,1,1000,gap)==0);
        assert(filter(&b,0,1010,gap)==0);
        assert(filter(&b,1,1010+gap-1,gap)==1);
        assert(filter(&b,0,1010+gap-1,gap)==1);
        assert(filter(&b,1,1010+burstLimit(gap),gap)==0);
        assert(filter(&b,0,1020+burstLimit(gap),gap)==0);
        cases+=6;
        b=(Button){0};
        assert(filter(&b,1,UINT_MAX-3,gap)==0);
        assert(filter(&b,0,UINT_MAX-2,gap)==0);
        assert(filter(&b,1,(unsigned)(UINT_MAX-2+gap),gap)==0);
        cases+=3;
    }
    Button b={0};assert(filter(&b,0,0,35)==0);cases++;
    printf("%u verificacoes do filtro portatil passaram.\n",cases);
    return 0;
}
