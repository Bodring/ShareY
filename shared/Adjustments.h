#pragma once
// Logical coordinates on either platform. Caller supplies the zoom-adjusted tolerance.
typedef struct { double offset, guide, tolerance; int active; } SYSnap;
static inline SYSnap sySnapAxis(SYSnap best, double origin, double length, double other, double extent) {
    for(int i=0;i<3;i++) for(int j=0;j<3;j++) {
        double anchor=other+j*extent/2, delta=anchor-(origin+i*length/2);
        double distance=delta < 0 ? -delta : delta;
        if(distance < best.tolerance || (!best.active && distance==best.tolerance)) {
            best.active=1; best.guide=anchor; best.offset=delta; best.tolerance=distance;
        }
    }
    return best;
}
static inline double syAlignment(double origin,double length,double start,double span,int edge) {
    return start-origin+(span-length)*edge/2;
}
static inline double sySpacing(double span,double total,int count) {
    return count>1 ? (span-total)/(count-1) : 0;
}
static inline int syCaptureDelay(int seconds) { return seconds>=0 && seconds<=10 ? seconds : 0; }
static inline int syClipboardInterval(int index) {
    static const int values[]={15,30,60,120,300};
    return (unsigned)index < sizeof(values)/sizeof(*values) ? values[index] : 0;
}
