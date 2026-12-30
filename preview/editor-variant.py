"""Document-only additions to the shared Win32 editor in the build directory."""

# Offer reduced PNG sizes for files and projects. The live capture path has
# separate density constraints and keeps its original six choices.
patch("FrameScale.h",
    ("static int scaleCount(void){return windowArea()?densityCount():6;}", """static const int projectSteps[]={25,50,75,100,150,200,300,400,800};
static int scaleCount(void){return inProject()?(int)ARRAYSIZE(projectSteps):windowArea()?densityCount():6;}"""),
    ("return windowArea()?densityPercent(i):scaleSteps[i];","return inProject()?projectSteps[i]:windowArea()?densityPercent(i):scaleSteps[i];"),
    ("RECT box,key[6];","RECT box,key[ARRAYSIZE(projectSteps)];"),
    ("static void scaleName(WCHAR out[16],int n){", '''static void scaleName(WCHAR out[16],int n){
    if(inProject()){StringCchPrintfW(out,16,L"%d%%",n);return;}'''),
    ("if(shot.review&&shot.mark.active){\n        RECT area=selectionRect();", """if(inProject()||(shot.review&&shot.mark.active)){
        RECT area=shot.review?selectionRect():lb.desktop;"""),
    ("int panelHeight=renderSource||windowArea()?166:186;", "int panelHeight=inProject()?203:renderSource||windowArea()?166:186;"),
    ("if(value<100||value>800)return;", "if(value<(inProject()?25:100)||value>800)return;"),
    ("if(w&&!renderSource&&value>100", "if(w&&!inProject()&&!renderSource&&value>100"),
    ("return scaleOption(i);\n    return 100;", "return scaleOption(i);\n    return scaleOption(0);"),
    ("line.top=b.top+scalePixel(133);line.bottom=b.top+scalePixel(159);",
        "line.top=b.top+scalePixel(inProject()?170:133);line.bottom=b.top+scalePixel(inProject()?196:159);"),
    ("if(!renderSource&&!windowArea()){", "if(!inProject()&&!renderSource&&!windowArea()){"),
    ("if(!large&&windowArea())return scaleTip();", '''if(!large&&inProject()){
        static const LPCWSTR png[LANG_COUNT]={L"Масштаб только для PNG",L"PNG export scale only",L"Nur für den PNG-Export",L"Solo para exportar PNG",L"Échelle du PNG uniquement",L"仅缩放导出的 PNG"};
        return png[currentLanguage];
    }
    if(!large&&windowArea())return scaleTip();'''))
patch("DenseScale.h",("static int outputEdge(int length,int percent){", """static BOOL inProject(void);
static int outputEdge(int length,int percent){
    if(inProject()&&length>0&&percent<100)return max(1,MulDiv(length,percent,100));"""))
patch("ProjectEditor.h",("int tw=MulDiv(w,scale,100),th=MulDiv(h,scale,100);","int tw=outputEdge(w,scale),th=outputEdge(h,scale);"),
      ("if(!inProject()||tw>32768", "if(!inProject()||tw<1||th<1||tw>32768"))
patch("MarkProject.cpp",
    ("percent>=100&&percent<=800","percent>=25&&percent<=800"),
    ("int tw=MulDiv(w,percent,100),th=MulDiv(h,percent,100);", """int tw=MulDiv(w,percent,100),th=MulDiv(h,percent,100);
    if(percent<100){if(!tw)tw=1;if(!th)th=1;}"""),
    ("check(g.DrawImage(&src,Rect(0,0,tw,th),0,0,w,h,UnitPixel)==Ok);", """if(percent<100){
            // Mirror the border for the filter rather than sampling transparent
            // pixels outside an opaque document.
            ImageAttributes edges;
            check(edges.SetWrapMode(WrapModeTileFlipXY)==Ok);
            check(g.SetPixelOffsetMode(PixelOffsetModeHalf)==Ok);
            check(g.DrawImage(&src,Rect(0,0,tw,th),0,0,w,h,UnitPixel,&edges)==Ok);
        }else check(g.DrawImage(&src,Rect(0,0,tw,th),0,0,w,h,UnitPixel)==Ok);"""))

if "--test" in sys.argv:
    shutil.copy2(here/'ProjectChecks.h',src/'tests/ProjectChecks.h')
    patch('tests/projects.c',
        ('int wmain(int argc,WCHAR **args){','#include "ProjectChecks.h"\nint wmain(int argc,WCHAR **args){'),
        ('    dropScratch(&preview);','    dropScratch(&preview);\n    checkPngScale();'))


# Keep Line and Arrow as independent toolbar shortcuts, project IDs and style
# slots. A single endpoint toggle also works on a previously drawn segment.
patch("MarkBar.h",
    ("MBP_LAST, MBP_SPECTRUM", "MBP_HEAD, MBP_LAST, MBP_SPECTRUM"),
    ('        {L"Прозрачно",L"Transparent",', '''        {L"Наконечник стрелки",L"Arrowhead",L"Pfeilspitze",L"Punta de flecha",L"Pointe de flèche",L"箭头"},
        {L"Прозрачно",L"Transparent",'''),
    ("113,64,28,48,80,72};","113,64,28,48,80,72,42};"),
    ("if(props&SY_DASH)ids[count++]=MBP_DASH;", """if(props&SY_DASH)ids[count++]=MBP_DASH;
    if(tool==7||tool==8)ids[count++]=MBP_HEAD;"""))
patch("MarkBarPaint.h",
    ("BOOL selected=mbp.menu==c||(c==MBP_BOLD&&style->bold)", "BOOL selected=mbp.menu==c||(c==MBP_HEAD&&mbp.tool==8)||(c==MBP_BOLD&&style->bold)"),
    ('if(c==MBP_BOLD){mbStr(dc,k,L"B"', '''if(c==MBP_HEAD){
                int y=(k.top+k.bottom)/2,x=k.right-mbPx(9),leg=mbPx(6);
                HPEN pen=CreatePen(PS_SOLID,max(1,mbPx(2)),selected?accent:fg);
                if(pen){
                    HGDIOBJ prior=SelectObject(dc,pen);
                    MoveToEx(dc,k.left+mbPx(9),y,NULL);LineTo(dc,x,y);
                    POINT end[]={{x-leg,y-leg},{x,y},{x-leg,y+leg}};
                    Polyline(dc,end,3);SelectObject(dc,prior);DeleteObject(pen);
                }
                continue;
            }
            if(c==MBP_BOLD){mbStr(dc,k,L"B"'''))
patch("MarkInput.h",
    ("static BOOL propsMouse(HWND w,UINT msg,POINT p,int wheel){", """static void pvSwitchEndpoint(HWND w){
    Mark *m=focusedMark();
    if(!m){
        int tool=studioTool();
        if(!ed.pick.count&&(tool==7||tool==8))studioChoose(w,tool==7?8:7);
        return;
    }
    if(m->locked||(m->tool!=7&&m->tool!=8)||!recordDelta(ed.pick.focus-1,FALSE,FALSE))return;
    dirtyMark(m);
    m->tool=m->tool==7?8:7;
    dirtyMark(m);
    layoutForPick(w);finishChange();
}
static BOOL propsMouse(HWND w,UINT msg,POINT p,int wheel){"""),
    ("    BOOL handled=markBarMouse(w,msg,p,wheel,activeStyle());", """    if(msg==WM_LBUTTONDOWN&&!mbp.menu&&!mbp.sampler&&!mbp.drag&&mbHit(p)==MBP_HEAD){
        mbClearHelp(w);pvSwitchEndpoint(w);mbp.pressed=TRUE;mbRefresh(w);
        return TRUE;
    }
    BOOL handled=markBarMouse(w,msg,p,wheel,activeStyle());"""))
patch("MarkActions.h",("key=='A'?8:key=='E'?18:", "key=='A'?(shift?7:8):key=='E'?18:"))
patch("EditorHelp.h",('        rows[n++]=(EditorShortcut){L"Shift + →"', '''        rows[n++]=(EditorShortcut){L"Shift + A",barLabel(7)};
        rows[n++]=(EditorShortcut){L"Shift + →"'''))
