#ifndef CF_SAUDE_H
#define CF_SAUDE_H
/* Raw Input is a corroborating signal, not a proof of removal. Require
   several button packets and a quiet hook across a grace interval. */
typedef struct { unsigned seen, start, packets; int suspect; } HookHealth;
static inline void healthReset(HookHealth *h,unsigned seen){
    *h=(HookHealth){0};h->seen=seen;
}
static inline void healthRaw(HookHealth *h,unsigned seen,unsigned now){
    if(seen!=h->seen)healthReset(h,seen);
    if(!h->packets)h->start=now;
    if(h->packets<1000)h->packets++;
}
static inline int healthCheck(HookHealth *h,unsigned seen,unsigned now){
    if(seen!=h->seen){healthReset(h,seen);return 0;}
    if(h->packets>=3 && now-h->start>=500)h->suspect=1;
    /* Sparse isolated packets must not accumulate indefinitely. */
    if(!h->suspect && h->packets && now-h->start>1500)healthReset(h,seen);
    return h->suspect;
}
#endif
