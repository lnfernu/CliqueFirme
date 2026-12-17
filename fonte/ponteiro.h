/* Compact adaptive jitter filter. Never warp the cursor. A near-anchor
   candidate can be held for at most four samples or sixteen milliseconds;
   coherent movement and all held-button movement pass. */
typedef struct {
    POINT anchor;
    int ready, dx, dy;
    unsigned run, reversals, held;
    DWORD lastSample, firstAligned, lastReversal, holdStart;
} PointerFilter;
static PointerFilter pointer;
static UINT jitterRadius=2, stabilize;
static void resetPointer(void){pointer=(PointerFilter){0};}
static int acceptPosition(POINT p){
    resetPointer();pointer.anchor=p;pointer.ready=1;return 0;
}
static int suppressMove(const MSLLHOOKSTRUCT *m){
    if(!pointer.ready || (m->flags&LLMHF_INJECTED) || buttons[0].down || buttons[1].down ||
       ((GetAsyncKeyState(VK_LBUTTON)|GetAsyncKeyState(VK_RBUTTON)|
         GetAsyncKeyState(VK_MBUTTON)|GetAsyncKeyState(VK_XBUTTON1)|
         GetAsyncKeyState(VK_XBUTTON2))&0x8000))return acceptPosition(m->pt);
    long long dx=(long long)m->pt.x-pointer.anchor.x,dy=(long long)m->pt.y-pointer.anchor.y;
    int radius=(int)active.radius,outer=2*radius;
    if(dx < -outer || dx > outer || dy < -outer || dy > outer)return acceptPosition(m->pt);
    int distance=(int)(dx*dx+dy*dy);
    if(distance>outer*outer)return acceptPosition(m->pt);
    if(!distance){pointer.held=0;return 0;} /* No visible motion. */
    DWORD interval=m->time-pointer.lastSample;
    if(interval>100){pointer.run=0;pointer.dx=pointer.dy=0;pointer.reversals=0;}
    if(m->time-pointer.lastReversal>100)pointer.reversals=0;
    int dot=pointer.dx*(int)dx+pointer.dy*(int)dy;
    if(dot<0 && interval<=32){
        if(pointer.reversals<4)++pointer.reversals;
        pointer.lastReversal=m->time;
    }
    if(dot<=0 || !pointer.run){pointer.run=1;pointer.firstAligned=m->time;}
    else if(pointer.run<8)++pointer.run;
    pointer.dx=(int)dx;pointer.dy=(int)dy;pointer.lastSample=m->time;
    int noisy=pointer.reversals>=2;
    if((!noisy && distance>radius*radius) ||
       (!noisy && pointer.run>=2) ||
       (noisy && (pointer.run>=4 || m->time-pointer.firstAligned>=16)))
        return acceptPosition(m->pt);
    if(pointer.held>=4 || (pointer.held && m->time-pointer.holdStart>=16))
        return acceptPosition(m->pt);
    if(!pointer.held)pointer.holdStart=m->time;
    ++pointer.held;return 1;
}
