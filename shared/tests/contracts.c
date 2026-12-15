// Build-time checks only. The executable is never linked into either application.
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
#include "../Portable.h"

static void seriesTests(void){
    uint8_t rows[32*200]={0};
    assert(!syOverlapRows(rows,rows+32,96)); // flat and indistinguishable
    for(int y=0;y<200;y++)for(int x=0;x<32;x++)rows[32*y+x]=(uint8_t)(y*79+x*17);
    assert(syOverlapRows(rows,rows+64*32,96)==32);
    assert(!syOverlapRows(rows,rows,96));
    assert(!syOverlapRows(rows,rows+96*32,96));
    assert(!syOverlapRows(rows,rows,47)&&!syOverlapRows(rows,rows,16385));
    for(int y=0;y<200;y++)for(int x=0;x<32;x++)rows[32*y+x]=(uint8_t)((y%8)*30);
    assert(!syOverlapRows(rows,rows+32*8,96)); // repeating lines
    assert(sySeriesFits(24,2000,24000)&&sySeriesFits(1,10,32768));
    assert(!sySeriesFits(25,1,1)&&!sySeriesFits(2,2001,24000));
    assert(!sySeriesFits(2,1,32769)&&!sySeriesFits(2,2147483647,32768));
    assert(!sySeriesFits(0,1,1)&&!sySeriesFits(1,0,1));
}
static void iniTests(void){
    int values[SY_INI_COUNT]={0},out[SY_INI_COUNT]={0};
    int count=0;
    for(int i=0;i<NSET;i++)values[i]=meta[i].def;
    values[SY_INI_BAR_RADIUS]=-1;
    values[SY_INI_SECONDS]=30;
    values[SY_INI_WIDTH]=300;
    values[SY_INI_DISMISS]=5;
    for(int i=0;i<SY_INI_COUNT;i++)if(syIniName(i))count++;
    assert(count==37);
    char bytes[SY_INI_BUFFER];
    int n=syIniEncode(values,bytes,sizeof(bytes));
    assert(n>0&&!strstr(bytes,"Language")&&!strstr(bytes,"Folder=")&&!strstr(bytes,"KeyRegion"));
    assert(syIniParse(bytes,n,0,0,out)==count);
    for(int i=0;i<SY_INI_COUNT;i++)assert(out[i]==(syIniName(i)?values[i]:SY_INI_MISSING));
    assert(!syIniEncode(values,bytes,10));
    const char input[]="\xef\xbb\xbf; heading\n[other]\nQuality=0\r\n[liTE]\n\tQuaLity = 77 \nFolder=X\n# ok\nCopy=1";
    assert(syIniParse(input,sizeof(input)-1,0,0,out)==2&&out[QUALITY]==77&&out[COPY]==1);
    const char *bad[]={"[Lite]\nSave=0\nCopy=0","[Lite]\nCopy=0","[Lite]\nFolder=private",
        "[Lite]\nQuality=3\nQuAlItY=4","[Lite]\nQuality=88\nClipboardSeconds=31",
        "[Lite]\nClearClipboard=2","[Lite]\nSave=1\n[Lite]\nCopy=0","[Lite]\nQuality=9999999999999",
        "[Lite]\nPreviewWidth=301","[Lite]\nPreviewSeconds=1","[Lite]\nCaptureDelay=11",
        "[Lite]\nFileTime=4","[Lite]\nToolbarRadius=-2","[Lite]\nScaleAll=1a","[Lite]\nSave=1\nCopy"};
    int saved[SY_INI_COUNT];memcpy(saved,out,sizeof(out));
    for(size_t i=0;i<sizeof(bad)/sizeof(*bad);i++)assert(!syIniParse(bad[i],strlen(bad[i]),0,1,out));
    assert(!syIniParse(input,sizeof(input),0,1,out)&&!syIniParse(input,SY_INI_MAX+1,0,1,out));
    assert(!memcmp(saved,out,sizeof(out)));
}
int main(void) {
    iniTests();
    for(int id=1;id<=LB_TOOLS;id++)for(unsigned lang=0;lang<SY_TOOL_LANGUAGES;lang++)
        assert(syToolTitle(id,lang)&&*syToolTitle(id,lang));
    assert(!*syToolTitle(0,1)&&!*syToolTitle(LB_TOOLS+1,3));
    seriesTests();
    for(int i=-50000;i<=50000;i++) {
        SYSnap initial = {0,0,4,0};
        SYSnap match=sySnapAxis(initial,i,20,i+23,10);
        assert(match.active && match.offset==3 && match.guide==i+23);
        assert(!sySnapAxis(initial,i,20,i+25,10).active);
        assert(syAlignment(i,10,i-30,70,1)==0 && syAlignment(i,10,i-30,70,2)==30);
        assert(sySpacing(100,70,4)==10 && sySpacing(100,70,1)==0);
        assert(syCaptureDelay(i)==(i>0 && i<=10 ? i : 0));
    }
    assert(syClipboardInterval(-1)==0 && syClipboardInterval(1)==30 && syClipboardInterval(5)==0);
    for (int width = 700; width <= 3840; ++width) {
        SYWorkspaceLayout layout = syWorkspaceLayout(width, 254, 0, 0);
        int content = width - 2*layout.inset - layout.sidebar;
        assert(content >= 528);
        assert(layout.compact == (width < 846));
        assert(layout.stackCards == (content < 600));
        assert(syWorkspaceLayout(width,254,1,0).compact);
        assert(!syWorkspaceLayout(width,254,0,1).compact);
        for (int n = 1; n <= 22; ++n) {
            int columns = syToolColumns(content - 14,n);
            assert(columns >= 1 && columns <= n && columns*24 <= content - 14);
        }
    }
    assert(syToolColumns(527,22)==11 && syToolColumns(528,22)==22);
    const unsigned char dark[] = {0,0,0,255, 20,20,20,255, 0,0,0,0};
    const unsigned char light[] = {255,255,255,255, 180,180,180,180};
    assert(syToolbarPlate(dark,3,26)==1 && syToolbarPlate(dark,3,255)==0);
    assert(syToolbarPlate(light,2,240)==-1 && syToolbarPlate(light,2,26)==0);
    assert(syToolbarPlate(dark+4,2,26)==0);
    assert(sySegmentHit(50,51,0,0,100,100,2) && !sySegmentHit(20,70,0,0,100,100,3));
    assert(sySegmentHit(2,2,2,2,2,2,1) && !sySegmentHit(2,5,2,2,2,2,1));
    assert(syGripDegrees(GRIP_LEFT)==0 && syGripDegrees(GRIP_BOTTOM)==90);
    assert(syGripDegrees(GRIP_RIGHT|GRIP_TOP)==45 && syGripDegrees(GRIP_LEFT|GRIP_BOTTOM)==45);
    assert(syGripDegrees(GRIP_LEFT|GRIP_TOP)==135 && syGripDegrees(GRIP_RIGHT|GRIP_BOTTOM)==135);
    const unsigned char movable[] = {0,1,0,1,1,0};
    assert(syLayerTarget(movable,6,1,1,0)==3 && syLayerTarget(movable,6,1,1,1)==4);
    assert(syLayerTarget(movable,6,4,0,0)==3 && syLayerTarget(movable,6,4,0,1)==1);
    assert(syLayerTarget(movable,6,1,0,1)==1 && syLayerTarget(movable,6,2,1,0)==2);
    const unsigned char selected[] = {0,1,0,1,0,0};
    int order[6];
    assert(syOrderLayers(movable,selected,6,1,0,order));
    assert(order[1]==4 && order[2]==2 && order[3]==1 && order[4]==3);
    assert(!syOrderLayers(movable,selected,6,0,1,order));
    const unsigned char split[] = {0,1,0,0,1,0};
    assert(syOrderLayers(movable,split,6,0,1,order));
    assert(order[1]==1 && order[2]==2 && order[3]==4 && order[4]==3);
    SYBox frame = { 10,20,110,80 };
    SYBox fit = syAdjustFrame(frame,GRIP_RIGHT|GRIP_BOTTOM,60,40,3,480,360);
    assert(fit.right==170 && fit.bottom==110 && fit.left==10 && fit.top==20);
    fit=syAdjustFrame(frame,GRIP_MOVE,-20,500,0,480,360);
    assert(fit.left==0 && fit.top==300 && fit.bottom==360);
    assert((syToolProperties(10)&SY_FONT) && (syToolProperties(21)&SY_STRENGTH));
    assert(syToolProperties(15)==(SY_SYMBOL|SY_OPACITY) && !syToolProperties(18));
    assert(sySymbolCount() == 42 && sySwatchCount() == 42);
    assert(!sySymbol(sySymbolCount()) && sySwatch(sySwatchCount()) == 0);
    for (unsigned i = 0; i < sySymbolCount(); ++i) {
        assert(sySymbol(i) && *sySymbol(i) && wcslen(sySymbol(i)) < 16);
        assert(sySwatch(i) <= 0xffffff);
    }
    assert(KEY_COUNT == 8 && LB_TOOLS == 22);
    assert(syCommand(5)==103 && syCommand(6)==1000 && syCommand(7)==1001);
    for (unsigned i = 0; i < KEY_COUNT; ++i) {
        assert(syCommand(i));
        for (unsigned j = 0; j < i; ++j) assert(syCommand(i) != syCommand(j));
    }
    for (int i = 1; i <= LB_TOOLS; ++i) {
        assert(syToolName(i) && *syToolName(i));
        for (int j = 1; j < i; ++j) assert(wcscmp(syToolName(i), syToolName(j)));
    }
    assert(!syToolName(0) && !syToolName(LB_TOOLS+1));
    assert(!wcscmp(syToolName(8), L"Arrow"));
    for (int i = 0; i < NSET; ++i) {
        if (i >= BIND_REGION && i <= BIND_PICK) continue;
        assert(sySettingName(i) && *sySettingName(i));
        assert(syPreference(i, meta[i].def) == meta[i].def);
        assert(syPreference(i, meta[i].max + 1) == meta[i].def);
    }
    for (unsigned i = 0; i < FP_COUNT; ++i) assert(syFileKey(i) && syFileLimit(i));
    assert(syRandomLength(0) == 10 && syRandomLength(1) == 0);
    for (int i = 0; syThemeFamily(i) >= 0; ++i) {
        for (int light = 0; light < 2; ++light) {
            int variant = themeVariant(syThemeFamily(i), light);
            assert(syThemeName(variant));
            assert(syThemeColor(variant, light, 0) != syThemeColor(variant, light, 1));
        }
    }
    VideoPrefs prefs = {0};
    for (int format = 0; format < 2; ++format) {
        for (int preset = VID_SMALL; preset <= VID_HIGH; ++preset) {
            videoSelect(&prefs, format, preset);
            for (int j = 0; j < 3; ++j) {
                int key = videoFields[format][j];
                assert(videoValue(&prefs, key) == videoPresets[format][preset][j]);
            }
        }
    }
    videoChange(&prefs, VID_MP4_FPS, 24);
    videoSelect(&prefs, 0, VID_HIGH);
    videoSelect(&prefs, 0, VID_CUSTOM);
    assert(videoValue(&prefs, VID_MP4_FPS) == 24);
    videoChange(&prefs,VID_BITRATE,10);
    videoChange(&prefs,VID_BITRATE,17);
    videoChange(&prefs,VID_HEVC,1);
    videoChange(&prefs,VID_MIC,1);
    videoSelect(&prefs,0,VID_BALANCED);
    assert(videoValue(&prefs,VID_BITRATE)==10 && videoValue(&prefs,VID_HEVC));
    assert(videoValue(&prefs,VID_MIC) && !videoValue(&prefs,VID_SOUND));
    assert(videoValue(&prefs,VID_MP4_CRF)==23);
    uint8_t grid[1024*4],indices[1024],table[768];
    for(int i=0;i<1024;i++){
        grid[4*i]=(i%32)*8;grid[4*i+1]=(i/32)*8;grid[4*i+2]=0;grid[4*i+3]=255;
    }
    for(int limit=64;limit<=256;limit*=2){
        assert(syGifPalette(grid,1024,limit,indices,table)==limit);
        for(int i=0;i<1024;i++)assert(indices[i]<limit);
    }
    assert(syGifPalette(grid,1,64,indices,table)==1);
    assert(!syGifPalette(grid,1,127,indices,table));
    assert(syHSL(0, 255, 0).h == 120 && syHSL(255, 0, 128).h == 330);
    SYPoint p = syFitRatio((SYPoint){200, 50}, (SYPoint){31, 160}, 3);
    assert(p.x == 40 && p.y == 140);
    assert(syScreenSurfaceBytes(3840,2160,8)==66355200);
    assert(syScreenSurfaceBytes(8192,8192,8)==536870912);
    assert(!syScreenSurfaceBytes(INT32_MAX,INT32_MAX,8)&&!syScreenSurfaceBytes(1,1,16));
    assert(!syScreenSurfaceBytes(8192,8193,8)&&!syScreenSurfaceBytes(0,100,8));
    assert(syScreenFrameBytes(3840,2160)==33177600);
    assert(syScreenFrameBytes(8192,8192)==268435456);
    assert(!syScreenFrameBytes(8193,8192)&&!syScreenFrameBytes(0,1));
    assert(!syScreenFrameBytes(-1,3)&&!syScreenFrameBytes(INT32_MAX,INT32_MAX));
    assert(syOutputSize(3,7,150,0).width==5&&syOutputSize(3,7,150,0).height==11);
    assert(!syOutputSize(3840,2160,300,0).width&&syOutputSize(3840,2160,300,1).width==11520);
    assert(!syOutputSize(INT32_MAX,1,800,1).width&&!syOutputSize(2,3,99,0).width);
    assert(!syUseJpeg(2,2048000,2048)&&syUseJpeg(2,2048001,2048));
    assert(!syUseJpeg(0,9000000,1)&&syUseJpeg(1,0,2048));
    puts("ShareY shared contracts passed.");
    return 0;
}
