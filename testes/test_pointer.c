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
    (void)jitterRadius;(void)stabilize;
    for(unsigned r=1;r<=8;r++){
        active.radius=r;resetPointer();acceptPosition((POINT){0,0});
        unsigned streak=0,local=0;
        for(DWORD t=0;t<20000;t++){
            MSLLHOOKSTRUCT m={{(t%2)?1:-1,0},0,t};
            int b=suppressMove(&m);
            if(b){assert(++streak<=4);blocked++;local++;}
            else streak=0;
            n++;
        }
        assert(local>0);
        resetPointer();MSLLHOOKSTRUCT m={{100,100},0,20001};assert(!suppressMove(&m));
        m.pt.x+=100; m.time++;assert(!suppressMove(&m));
        m.pt.x++;m.time++;suppressMove(&m);m.pt.x++;m.time++;assert(!suppressMove(&m));
        physical=1;for(int i=0;i<20;i++){m.time++;m.pt.x++;assert(!suppressMove(&m));n++;}physical=0;
        buttons[0].down=1;for(int i=0;i<20;i++){m.time++;assert(!suppressMove(&m));n++;}buttons[0].down=0;
        m.flags=LLMHF_INJECTED;assert(!suppressMove(&m));assert(!suppressPrecision(&m,m.time));assert(!suppressPro(&m,m.time));assert(!suppressAdaptivePro(&m,(unsigned long long)m.time*1000));assert(!suppressFusion(&m,(unsigned long long)m.time*1000));
    }
    /* Same candidate model for HF5 classic and new mode: 1px steps from
       the most recently delivered cursor position at 125 Hz. */
    active.radius=2;
    unsigned classic=0,adaptive=0;
    for(int mode=0;mode<2;mode++){
        resetPointer();int x=0;
        MSLLHOOKSTRUCT m={{0,0},0,1000};
        if(mode)suppressPrecision(&m,m.time);else suppressMove(&m);
        for(unsigned i=1;i<=1000;i++){
            m.pt.x=x+1;m.time=1000+8*i;
            int b=mode?suppressPrecision(&m,m.time):suppressMove(&m);
            if(!b){x++;if(mode)adaptive++;else classic++;}
        }
    }
    assert(adaptive==1000 && classic==500);
    /* Real button-state wrapper: no suppression during held-button move. */
    physical=1;
    for(unsigned i=0;i<1000;i++){
        MSLLHOOKSTRUCT m={{(i%2)?1:-1,0},0,i};
        assert(!suppressPrecision(&m,m.time));assert(!suppressPro(&m,m.time));assert(!suppressAdaptivePro(&m,(unsigned long long)m.time*1000));assert(!suppressFusion(&m,(unsigned long long)m.time*1000));
    }
    physical=0;buttons[1].down=1;
    for(unsigned i=0;i<1000;i++){
        MSLLHOOKSTRUCT m={{(i%2)?1:-1,0},0,i};
        assert(!suppressPrecision(&m,m.time));assert(!suppressPro(&m,m.time));assert(!suppressAdaptivePro(&m,(unsigned long long)m.time*1000));assert(!suppressFusion(&m,(unsigned long long)m.time*1000));
    }
    buttons[1].down=0;
    printf("Micromovimentos dirigidos de 1px: classico %u/1000, adaptativo %u/1000.\n",classic,adaptive);
    printf("%u amostras de ponteiro; %u supressoes.\n",n,blocked);
}
