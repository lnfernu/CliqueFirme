/* A delayed observer counts one sample, including after system resume. */
typedef struct { long heartbeat; unsigned missed; } InputMonitor;
static int stalled(InputMonitor *m,long current,int fullWait){
    if(current!=m->heartbeat){m->heartbeat=current;m->missed=0;}
    else if(fullWait && m->missed<6)++m->missed;
    return m->missed>=6;
}

/* When Windows may still see a down, pass physical edges until its matching up. */
static int passUntilUp(int *recovering,int press){
    if(!*recovering)return 0;
    if(!press)*recovering=0;
    return 1;
}
