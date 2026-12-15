#pragma once
typedef struct { int x, y; } SYPoint;
static const SYPoint ratios[]={{1,1},{1,1},{4,3},{16,9},{9,16}};

static inline SYPoint syFitRatio(SYPoint start, SYPoint end, int ratio) {
    if (ratio < 1 || ratio > 4) return end;
    SYPoint unit = ratios[ratio];
    int dx = end.x - start.x, dy = end.y - start.y;
    int nx = (dx < 0 ? -dx : dx) / unit.x;
    int ny = (dy < 0 ? -dy : dy) / unit.y;
    int count = nx < ny ? nx : ny;
    return (SYPoint){start.x + (dx < 0 ? -count : count) * unit.x,
                     start.y + (dy < 0 ? -count : count) * unit.y};
}

// Both adapters pass top-left, physical pixel coordinates.
enum { GRIP_LEFT=1, GRIP_RIGHT=2, GRIP_TOP=4, GRIP_BOTTOM=8, GRIP_MOVE=16 };
// Undirected resize axis, counterclockwise from the horizontal before rotation.
static inline int syGripDegrees(int grip) {
    if (!(grip & (GRIP_TOP | GRIP_BOTTOM))) return 0;
    if (!(grip & (GRIP_LEFT | GRIP_RIGHT))) return 90;
    return (!!(grip & GRIP_TOP) == !!(grip & GRIP_RIGHT)) ? 45 : 135;
}

typedef struct { int left, top, right, bottom; } SYBox;
static inline int syMinInt(int a,int b){ return a<b?a:b; }
static inline int syMaxInt(int a,int b){ return a>b?a:b; }
static inline SYBox syAdjustFrame(SYBox r,int grip,int dx,int dy,int ratio,int w,int h){
    if(grip==GRIP_MOVE){
        dx=syMaxInt(-r.left,syMinInt(dx,w-r.right)); dy=syMaxInt(-r.top,syMinInt(dy,h-r.bottom));
        r.left+=dx; r.right+=dx; r.top+=dy; r.bottom+=dy;
        return r;
    }
    int left=(grip&GRIP_LEFT)!=0,top=(grip&GRIP_TOP)!=0;
    if(left)r.left=syMaxInt(0,syMinInt(r.left+dx,r.right-3));
    if(top)r.top=syMaxInt(0,syMinInt(r.top+dy,r.bottom-3));
    if(grip&GRIP_RIGHT)r.right=syMinInt(w,syMaxInt(r.left+3,r.right+dx));
    if(grip&GRIP_BOTTOM)r.bottom=syMinInt(h,syMaxInt(r.top+3,r.bottom+dy));
    if(ratio>0&&ratio<(int)(sizeof(ratios)/sizeof(*ratios))){
        SYPoint unit=ratios[ratio];
        int nx=(r.right-r.left+unit.x/2)/unit.x,ny=(r.bottom-r.top+unit.y/2)/unit.y;
        int count=!(grip&(GRIP_LEFT|GRIP_RIGHT))?ny:
                   !(grip&(GRIP_TOP|GRIP_BOTTOM))?nx:syMinInt(nx,ny);
        int maxCount=syMinInt((left?r.right:w-r.left)/unit.x,(top?r.bottom:h-r.top)/unit.y);
        int minCount=syMaxInt((unit.x+2)/unit.x,(unit.y+2)/unit.y);
        if(maxCount>=minCount){
            count=syMaxInt(minCount,syMinInt(maxCount,count));
            if(left)r.left=r.right-count*unit.x;else r.right=r.left+count*unit.x;
            if(top)r.top=r.bottom-count*unit.y;else r.bottom=r.top+count*unit.y;
        }
    }
    return r;
}

static inline int sySegmentHit(double px,double py,double ax,double ay,double bx,double by,double tolerance){
    double x=bx-ax,y=by-ay,v=px-ax,w=py-ay,d=x*x+y*y;
    double t=d?(x*v+y*w)/d:0;
    if(t<0)t=0;
    if(t>1)t=1;
    x=v-x*t; y=w-y*t;
    return x*x+y*y<=tolerance*tolerance;
}
