#pragma once
// One list for saved preferences, the settings control, and pointer-wheel steps.
static const int loupeSteps[]={6,8,10,12,16,20,24};
static int loupeIndex(int zoom){
    for(int i=0;i<(int)ARRAYSIZE(loupeSteps);i++)if(zoom==loupeSteps[i])return i;
    return 1;
}
static int loupeCells(int zoom){return zoom<16?13:zoom<20?9:7;}
static int loupeStep(int zoom,int steps,BOOL cycle){
    int size=(int)ARRAYSIZE(loupeSteps),index=loupeIndex(zoom)+steps;
    if(cycle)index=(index%size+size)%size;
    return loupeSteps[max(0,min(index,size-1))];
}
static int wheelTicks(int *partial,int delta){
    // A reversal starts a new gesture. Retaining the previous remainder
    // would otherwise eat the first detent in the other direction.
    if((*partial>0&&delta<0)||(*partial<0&&delta>0))*partial=0;
    *partial+=delta;
    int ticks=*partial/WHEEL_DELTA;
    *partial%=WHEEL_DELTA;
    return ticks;
}
