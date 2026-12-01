#include <assert.h>
#include "../fonte/recuperacao.h"
int main(void){
    InputMonitor monitor={17,0};
    assert(!stalled(&monitor,17,1)); /* First wake after suspension. */
    assert(!stalled(&monitor,18,1)); /* Input thread resumed. */
    for(int i=0;i<5;i++)assert(!stalled(&monitor,18,1));
    assert(!stalled(&monitor,18,0));
    assert(stalled(&monitor,18,1)); /* Persistent stall still trips. */
    int recovery[2]={1,0};
    assert(passUntilUp(&recovery[0],1));
    assert(!passUntilUp(&recovery[1],1));
    assert(passUntilUp(&recovery[0],0));
    assert(!passUntilUp(&recovery[0],1));
}
