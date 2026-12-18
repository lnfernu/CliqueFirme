#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include "../fonte/precision_adaptive.h"
#include "../fonte/precision_pro.h"
int main(void){
 unsigned total=0,old=0,new=0;
 for(unsigned r=1;r<=8;r++)for(unsigned dt=1;dt<=24;dt++){
  AdaptivePro p={0};ProFilter q={0};int x=0,y=0,ideal=0;unsigned t=UINT_MAX-100;
  adaptiveMove(&p,0,0,t,r,0);proMove(&q,0,0,t,r,0);
  for(int i=0;i<1000;i++){int d=i%2?-1:1;t+=dt;ideal+=d;
   if(adaptiveMove(&p,x+d,0,t,r,0))new++;else x+=d;
   if(proMove(&q,y+d,0,t,r,0))old++;else y+=d;
   assert(ideal-x==p.debtX && abs(ideal-x)<=(int)r);total++;
  }
  for(int i=0;i<100;i++){t+=dt;assert(!adaptiveMove(&p,x+1,0,t,r,0));x++;}
  adaptiveReset(&p);x=0;adaptiveMove(&p,0,0,t,r,0);
  for(int i=0;i<5;i++){int d=i%2?-1:1;t+=dt;assert(!adaptiveMove(&p,x+d,0,t,r,0));x+=d;}
  assert(!adaptiveMove(&p,INT_MAX,INT_MIN,t+1,r,1));assert(!adaptiveMove(&p,INT_MIN,INT_MAX,t+2,r,0));
 }
 assert(new>0 && new<old);printf("Oscilacao regular: %u amostras, Pro %u, Adaptive %u bloqueios. Microcorrecoes curtas e movimento coerente preservados.\n",total,old,new);
}
