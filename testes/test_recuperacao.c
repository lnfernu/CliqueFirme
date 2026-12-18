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
    /* HF5: a final failed release cannot strand every subsequent drag.
       The next physical up recovers; then the left debounce still works,
       but subsequent genuine ups are passed without delayed injection. */
    assert(b.dragFault);
    assert(buttonEdge(&b,1,300,300,80,1,35)==CF_PASS);
    b.dragging=1;
    assert(buttonEdge(&b,0,320,320,80,1,35)==CF_PASS);
    assert(buttonEdge(&b,1,330,330,80,1,35)==CF_REPEAT);
    assert(buttonEdge(&b,0,331,331,80,1,35)==CF_BLOCK);
    Button right={0};
    assert(buttonEdge(&right,1,500,500,80,1,35)==CF_PASS);
    right.dragging=1;
    assert(buttonEdge(&right,0,520,520,80,1,35)==CF_DEFER);
    /* Retry success must not clear fault: the initial failed attempt
       signals that delaying future releases is unsafe. */
    buttonReleaseFailed(&right);
    buttonFinished(&right,1);
    assert(right.dragFault);
    assert(buttonEdge(&right,1,700,700,80,1,35)==CF_PASS);
    right.dragging=1;
    assert(buttonEdge(&right,0,720,720,80,1,35)==CF_PASS);
    /* Explicit Apply after recovery restores configured drag. */
    b.dragFault=0;
    assert(buttonEdge(&b,1,1000,1000,80,1,35)==CF_PASS);
    b.dragging=1;
    assert(buttonEdge(&b,0,1020,1020,80,1,35)==CF_DEFER);
    assert(buttonDue(&b,1055));buttonFinished(&b,1);
    assert(!b.dragFault && !b.down);
    puts("Recuperacao e monitor de entrada aprovados.");
}
