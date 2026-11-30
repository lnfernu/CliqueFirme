#include <assert.h>
#include <stdint.h>
#include <stdio.h>
typedef uint32_t DWORD;
typedef unsigned UINT;
typedef struct {long x,y;} POINT;
typedef struct {POINT pt;DWORD flags,time;} MSLLHOOKSTRUCT;
enum {LLMHF_INJECTED=1,VK_LBUTTON=1,VK_RBUTTON,VK_MBUTTON,VK_XBUTTON1,VK_XBUTTON2};
static int physical;
static int GetAsyncKeyState(int key){(void)key;return physical?0x8000:0;}
#include "../fonte/filter.h"
static Button buttons[2];
static struct {unsigned radius;} active;
#include "../fonte/ponteiro.h"
int main(void){
    unsigned n=0, blocked=0;
    for(unsigned r=1;r<=8;r++){
        active.radius=r;resetPointer();haveSuppressed=0;
        int prev=0,have=0;DWORD last=0;
        for(DWORD t=0;t<20000;t++){
            MSLLHOOKSTRUCT m={{(t%4<2)?0:1,0},0,t};
            int b=suppressMove(&m);
            if(b){assert(!prev);assert(!have||t-last>=12);have=1;last=t;blocked++;}
            prev=b;n++;
        }
        assert(have);
        resetPointer();MSLLHOOKSTRUCT m={{100,100},0,20001};assert(!suppressMove(&m));
        m.pt.x+=100; m.time++;assert(!suppressMove(&m));
        physical=1;for(int i=0;i<20;i++){m.time++;assert(!suppressMove(&m));n++;}physical=0;
        buttons[0].down=1;for(int i=0;i<20;i++){m.time++;assert(!suppressMove(&m));n++;}buttons[0].down=0;
    }
    printf("%u amostras verificadas; %u supressoes limitadas.\n",n,blocked);
    return 0;
}
