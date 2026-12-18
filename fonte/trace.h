#ifndef CF_TRACE_H
#define CF_TRACE_H
/* Fixed-size in-memory ring. No I/O, allocation, positions, key data or window names. */
enum { TRACE_SIZE=8192 };
typedef struct {unsigned t,event,kind,button,press,decision,flags,gap,quiet,age;} TraceEntry;
typedef struct {unsigned next,count;TraceEntry entries[TRACE_SIZE];} TraceRing;
static inline void traceAdd(TraceRing *r,TraceEntry e){
    r->entries[r->next]=e;r->next=(r->next+1)%TRACE_SIZE;
    if(r->count<TRACE_SIZE)r->count++;
}
static inline TraceEntry traceGet(const TraceRing *r,unsigned index){
    return r->entries[(r->next+TRACE_SIZE-r->count+index)%TRACE_SIZE];
}
static inline void traceClear(TraceRing *r){r->next=0;r->count=0;}
#endif
