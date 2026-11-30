/* Decide on real movement packets; never reposition the cursor. */
typedef struct {
    POINT anchor;
    int ready, dx, dy;
    unsigned run, reversals;
    DWORD lastSample, firstAligned, lastReversal;
} PointerFilter;
static PointerFilter pointer;
static UINT jitterRadius=2, stabilize;

static int acceptPosition(POINT p){
    pointer=(PointerFilter){0};
    pointer.anchor=p;pointer.ready=1;
    return 0;
}
static int jitterCandidate(const MSLLHOOKSTRUCT *m){
    if(!pointer.ready || (m->flags&LLMHF_INJECTED) || buttons[0].down || buttons[1].down)
        return acceptPosition(m->pt);

    long long dx=(long long)m->pt.x-pointer.anchor.x;
    long long dy=(long long)m->pt.y-pointer.anchor.y;
    int radius=(int)active.radius, outer=2*radius;
    /* Bound both axes before squaring, including coordinates on secondary displays. */
    if(dx < -outer || dx > outer || dy < -outer || dy > outer)
        return acceptPosition(m->pt);
    int distance=(int)(dx*dx+dy*dy);
    if(distance>outer*outer)return acceptPosition(m->pt);
    if((GetAsyncKeyState(VK_LBUTTON)|GetAsyncKeyState(VK_RBUTTON)|
        GetAsyncKeyState(VK_MBUTTON)|GetAsyncKeyState(VK_XBUTTON1)|
        GetAsyncKeyState(VK_XBUTTON2))&0x8000)return acceptPosition(m->pt);

    DWORD interval=m->time-pointer.lastSample;
    if(interval>600){pointer.run=0;pointer.dx=pointer.dy=0;}
    if(m->time-pointer.lastReversal>100)pointer.reversals=0;
    if(!distance)return 1;
    int dot=pointer.dx*(int)dx+pointer.dy*(int)dy;
    if(dot<0 && interval<=32){
        if(pointer.reversals<4)++pointer.reversals;
        pointer.lastReversal=m->time;
    }
    if(dot<=0 || !pointer.run){
        pointer.run=1;
        pointer.firstAligned=m->time;
    }else if(pointer.run<8)++pointer.run;
    pointer.dx=(int)dx;pointer.dy=(int)dy;pointer.lastSample=m->time;

    /* Expand the guarded area only when reversals indicate recent vibration. */
    int noisy=pointer.reversals>=2;
    if(!noisy && distance>radius*radius){pointer.anchor=m->pt;return 0;}
    DWORD consistentMs=m->time-pointer.firstAligned;
    if(pointer.run<2)return 1;
    if(noisy && pointer.run<5 && consistentMs<24)return 1;
    pointer.anchor=m->pt;
    if(noisy){pointer.reversals=0;}
    return 0;
}

/* Never suppress consecutive motion samples; at most one suppression per 12 ms.
   This deliberately favors cursor responsiveness over maximum jitter rejection. */
static DWORD lastSuppressed;
static int haveSuppressed, previousSuppressed;
static void resetPointer(void){
    pointer=(PointerFilter){0};previousSuppressed=0;
    /* Preserve the rate limit across button events and configuration changes. */
}
static int suppressMove(const MSLLHOOKSTRUCT *m){
    int candidate=jitterCandidate(m);
    if(!candidate){previousSuppressed=0;return 0;}
    if(previousSuppressed || (haveSuppressed && m->time-lastSuppressed<12)){
        previousSuppressed=0;return acceptPosition(m->pt);
    }
    haveSuppressed=1;previousSuppressed=1;lastSuppressed=m->time;
    return 1;
}
