#pragma once
// A rotated rectangle intersects each horizontal scanline in one span.
// Coordinates refer to pixel centres, even on partial redraws.
struct MarkMask {
    double x,y,c,s,w,h;
    RECT bounds;
    MarkMask()=default;
    MarkMask(RECT b,double angle):x(midX(b)),y(midY(b)),c(cos(angle)),s(sin(angle)),
        w(b.right-x),h(b.bottom-y),bounds(turnedBox(b,angle)){}
    static bool limit(double slope,double offset,double radius,double &left,double &right){
        if(fabs(slope)<1e-10)return fabs(offset)<=radius;
        double a=(-radius-offset)/slope,b=(radius-offset)/slope;
        left=fmax(left,fmin(a,b));right=fmin(right,fmax(a,b));return left<right;
    }
    bool span(int row,int &l,int &r)const{
        if(row<bounds.top||row>=bounds.bottom)return false;
        double dy=row+.5-y,first=l-x,last=r-x;
        if(!limit(c,s*dy,w,first,last)||!limit(-s,c*dy,h,first,last))return false;
        l=hi(l,int(ceil(first+x-.5-1e-8)));r=lo(r,int(ceil(last+x-.5-1e-8)));
        return l<r;
    }
};

static bool maskedEffect(const MarkCanvas &s,const Mark &m,RECT r,RECT bounds,bool rendered=false){
    if(!m.angle)return effect(s,m,r,bounds,rendered);
    MarkMask mask(r,m.angle);
    RECT hit;
    RECT full={0,0,s.sourceW,s.sourceH};
    if(!IntersectRect(&hit,&mask.bounds,&bounds)||!IntersectRect(&hit,&hit,&full))return true;
    if(m.tool==14){
        for(int y=hit.top;y<hit.bottom;y++){
            int l=hit.left,end=hit.right;if(!mask.span(y,l,end))continue;
            for(int x=l;x<end;x++){
                double dx=x+.5-mask.x,dy=y+.5-mask.y;
                int a=m.src.x+int(floor(mask.w+dx*mask.c+dy*mask.s));
                int b=m.src.y+int(floor(mask.h-dx*mask.s+dy*mask.c));
                if(a<0||b<0||a>=s.sourceW||b>=s.sourceH)continue;
                DWORD *dest=pixel(s,x,y);*dest=mixPixels(*dest,*sample(s,a,b),alpha(m.style.alpha));
            }
        }
        return true;
    }
    // Sample blur, pixelation and magnification in the original coordinate
    // system. Rotate only the mask. Bound scratch space even for large crops.
    int stride=hit.right-hit.left,rows=lo(128,hit.bottom-hit.top);
    DWORD *buffer=(DWORD*)malloc(size_t(stride)*rows*sizeof(DWORD));
    if(!buffer)return false;
    MarkCanvas part=s;part.pixels=buffer;part.w=stride;part.x=hit.left;
    bool ok=true;
    for(int y=hit.top;y<hit.bottom&&ok;y+=rows){
        part.y=y;part.h=lo(rows,hit.bottom-y);
        RECT band={hit.left,y,hit.right,y+part.h};
        ok=effect(part,m,mask.bounds,band,rendered);
        if(ok)for(int j=y;j<band.bottom;j++){
            int l=hit.left,end=hit.right;
            if(mask.span(j,l,end))memcpy(pixel(s,l,j),pixel(part,l,j),size_t(end-l)*sizeof(DWORD));
        }
    }
    free(buffer);return ok;
}

// Resolve the union of all spotlight holes after the last ordinary layer.
// Storage is proportional to one scanline, not the number of image pixels.
BOOL markPaintLights(MarkCanvas *surface,const Mark *marks,int count,const RECT *area){
    if(!surface||!surface->pixels||!marks||count<0||count>256||surface->w<1||surface->h<1||
        (area&&!markAreaValid(*area)))return FALSE;
    const MarkCanvas &s=*surface;
    MarkMask masks[256]={};
    int n=0,light=0;
    for(int i=0;i<count;i++)if(marks[i].tool==22){
        RECT b=markLocalBox(marks+i);
        if(area){
            auto x=[&](int v){return MulDiv(v-area->left,s.w,area->right-area->left);};
            auto y=[&](int v){return MulDiv(v-area->top,s.h,area->bottom-area->top);};
            b={x(b.left),y(b.top),x(b.right),y(b.bottom)};
        }
        if(!n)light=256-(clamp(marks[i].style.amount,1,50)*256+25)/50;
        masks[n++]=MarkMask(b,marks[i].angle);
    }
    if(!n)return TRUE;
    BYTE *inside=(BYTE*)malloc(s.w);
    if(!inside)return FALSE;
    for(int row=s.y;row<s.y+s.h;row++){
        memset(inside,0,s.w);
        for(int i=0;i<n;i++){
            int left=s.x,right=s.x+s.w;
            if(masks[i].span(row,left,right))memset(inside+(left-s.x),1,right-left);
        }
        DWORD *d=pixel(s,s.x,row);
        for(int x=0;x<s.w;x++)if(!inside[x]){
            DWORD v=d[x];
            d[x]=0xff000000u|((((v&0xff00ff)*light)>>8)&0xff00ff)|((((v&0xff00)*light)>>8)&0xff00);
        }
    }
    free(inside);return TRUE;
}
