#include <assert.h>
#include "../fonte/recuperacao.h"
#include "../fonte/filter.h"
#include <stdio.h>
int main(void){
    InputMonitor monitor={17,0};
    assert(!stalled(&monitor,17,1)); /* First wake after suspension. */
    assert(!stalled(&monitor,18,1)); /* Input thread resumed. */
    for(int i=0;i<5;i++)assert(!stalled(&monitor,18,1));
    assert(!stalled(&monitor,18,0));
    assert(stalled(&monitor,18,1)); /* Persistent stall still trips. */
    Button b={0};
    assert(buttonEdge(&b,0,10,10,80,1,35)==CF_PASS); /* startup mid-press */
    assert(buttonEdge(&b,0,11,11,80,1,35)==CF_BLOCK);
    assert(buttonEdge(&b,1,100,100,80,1,35)==CF_PASS);
    b.dragging=1;
    assert(buttonEdge(&b,0,110,110,80,1,35)==CF_DEFER);
    buttonFinished(&b,0);
    assert(buttonEdge(&b,1,150,150,80,1,35)==CF_REPEAT);
    assert(buttonEdge(&b,1,151,151,80,1,35)==CF_REPEAT);
    assert(buttonEdge(&b,0,152,152,80,1,35)==CF_RECOVER);
    assert(buttonEdge(&b,0,153,153,80,1,35)==CF_BLOCK);
    assert(!b.down && !b.recovering);
    puts("Recuperacao e monitor de entrada aprovados.");
}
