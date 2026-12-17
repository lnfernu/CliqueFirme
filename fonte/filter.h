#ifndef CF_FILTER_H
#define CF_FILTER_H
/* Shared portable state machine. Logical down and discarded physical press
   are mutually exclusive. Unknown state allows the first unmatched up. */
typedef struct {
    unsigned lastUp, released, started, delay;
    int cooldown, down, ignored, known, dragging, pending, recovering;
} Button;
enum { CF_PASS, CF_BLOCK, CF_REPEAT, CF_DEFER, CF_MERGE, CF_LATE, CF_RECOVER };
static inline int buttonEdge(Button *b,int press,unsigned eventTime,unsigned now,
                             unsigned gap,int drag,unsigned releaseDelay) {
    if(b->recovering){
        if(press)return CF_REPEAT; /* Windows may still hold the accepted down. */
        b->recovering=0;b->down=0;b->known=1;b->cooldown=1;
        b->lastUp=eventTime;b->dragging=0;return CF_RECOVER;
    }
    if(press){
        if(b->pending){
            int late=now-b->started>=b->delay;
            b->pending=0;
            /* If the deadline was missed, let the next real up close the
               logical press immediately instead of repeatedly delaying it. */
            if(late)b->recovering=1;
            return late?CF_LATE:CF_MERGE;
        }
        if(b->ignored || b->down)return CF_BLOCK;
        b->known=1;
        if(b->cooldown && eventTime-b->lastUp<gap){
            b->ignored=1;return CF_REPEAT;
        }
        b->down=1;b->cooldown=0;b->dragging=0;return CF_PASS;
    }
    if(b->ignored){b->ignored=0;return CF_BLOCK;}
    if(b->pending)return CF_BLOCK;
    if(b->down){
        if(drag && b->dragging){
            b->pending=1;b->released=eventTime;b->started=now;b->delay=releaseDelay;
            return CF_DEFER;
        }
        b->down=0;b->cooldown=1;b->lastUp=eventTime;b->dragging=0;
        return CF_PASS;
    }
    if(b->known)return CF_BLOCK;
    /* Starting/rearming while an externally accepted button was held. */
    b->known=1;b->cooldown=1;b->lastUp=eventTime;return CF_PASS;
}
static inline int buttonDue(const Button *b,unsigned now){
    return b->pending && now-b->started>=b->delay;
}
static inline void buttonFinished(Button *b,int success){
    b->pending=0;b->dragging=0;
    if(success){
        b->down=0;b->known=1;b->cooldown=1;b->lastUp=b->released;
    }else b->recovering=1;
}
static inline int filter(Button *b,int press,unsigned now,unsigned gap){
    return buttonEdge(b,press,now,now,gap,0,0)!=CF_PASS;
}
#endif
