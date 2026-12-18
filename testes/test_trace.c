#include <assert.h>
#include <stdio.h>
#include "../fonte/trace.h"
int main(void){
  static TraceRing r;
  for(unsigned i=0;i<100000;i++)traceAdd(&r,(TraceEntry){.t=i,.kind=1});
  assert(r.count==TRACE_SIZE);
  for(unsigned i=0;i<TRACE_SIZE;i++)assert(traceGet(&r,i).t==100000-TRACE_SIZE+i);
  traceClear(&r);assert(r.count==0);traceAdd(&r,(TraceEntry){.t=7});assert(traceGet(&r,0).t==7);
  puts("Trace: 100000 insercoes e ordem do ring aprovadas.");
}
