#ifndef CF_RELOGIO_H
#define CF_RELOGIO_H
/* Conversion avoids overflow from multiplying total elapsed ticks by 1000.
   The Windows counter frequency is validated before use. */
static inline unsigned counterMillis(unsigned base,unsigned long long elapsed,unsigned long long freq){
    if(!freq || freq>~0ULL/1000u)return base;
    return base+(unsigned)(elapsed/freq)*1000u+(unsigned)((elapsed%freq)*1000u/freq);
}
static inline unsigned long long counterMicros(unsigned long long elapsed,unsigned long long freq){
    if(!freq || freq>~0ULL/1000000u)return 0;
    return (elapsed/freq)*1000000u+(elapsed%freq)*1000000u/freq;
}
#endif
