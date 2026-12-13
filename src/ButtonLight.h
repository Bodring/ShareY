#pragma once
// Signed white/black mix in thousandths. Pure color math, independent of the window system.
// The broad shading is quiet at the text baseline, the short reflection stays at the rim.
typedef struct { int face, rim; } ButtonLight;
static inline ButtonLight buttonLight(int row,int height,int bevel,int down,int dark){
    int t=row*1000/(height-1),a=1000-t;
    int face=down ? -64*a/1000 + 17*t/1000 : 84*a*a/1000000 - 58*t/1000;
    int rim=down ? -175*a/1000+45*t/1000 : 78*a/1000-205*t/1000;
    if(row>0&&row<=bevel)face+=(down?-132:106)*(bevel+1-row)/bevel;
    if(row<height-1&&height-1-row<=bevel)face+=(down?25:-63)*(bevel+row+2-height)/bevel;
    if(dark&&!down){
        // Matte dark surfaces have a broad shoulder and a thin inner reflection.
        face=11+45*a/1000-112*t/1000*t/1000*t/1000;
        if(row>0&&row<=bevel)face+=48*(bevel+1-row)/bevel;
        if(bevel&&row==height-2)face-=66;
        rim=-120-510*t/1000;
    }
    return (ButtonLight){face,rim};
}
static inline unsigned litChannel(int base,int light){
    return (base*1000+(light>0?(255-base):base)*light+500)/1000;
}