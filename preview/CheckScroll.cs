#if PREVIEW_TEST
using System.Threading.Tasks;
using System.Drawing;
using System.IO;
using System.Linq;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task CheckScrollPixels(string name,bool bottom=false){
        // Check rendered pixels as well as CSS. This catches browser controls
        // painted over a custom track or hidden by a clipping ancestor.
        var bounds=json.Deserialize<double[]>(await JS(@"const r=$('.page-scroll').getBoundingClientRect();
            return [r.right/innerWidth,r.top/innerHeight,r.bottom/innerHeight]"));
        using(var image=new Bitmap(Path.Combine(QA,"ui-scroll-"+name+".png"))){
            int edge=(int)System.Math.Round(bounds[0]*image.Width);
            int end=(int)System.Math.Round(bounds[bottom?2:1]*image.Height);
            int sign=bottom?-1:1;
            int y=end+sign*34;
            var bg=image.GetPixel(edge-16,y);
            System.Func<int,int,bool> ink=(x,row)=>{
                var c=image.GetPixel(x,row);
                return System.Math.Abs(c.R-bg.R)+System.Math.Abs(c.G-bg.G)+System.Math.Abs(c.B-bg.B)>81;
            };
            var visible=Enumerable.Range(1,16).Where(dx=>ink(edge-dx,y)).ToArray();
            int inset=visible.Length>0?visible.Min()-1:0;
            int clearance=Enumerable.Range(3,35).FirstOrDefault(n=>ink(edge-9,end+n*sign));
            LogStep("pixels "+name+" width="+visible.Length+" gap="+inset+" end="+clearance);
            Verify("rendered "+name+" thumb and clear corners",visible.Length>=5&&visible.Length<=8&&
                inset>=5&&inset<=7&&clearance>=12&&clearance<=18);
        }
    }
    private async Task ScrollbarChecks(){
        await KeyHelpers();await Go("settings");
        await Act("mark scroll surfaces",@"
         window.scrollParts=()=>all('#desk *').filter(e=>e.offsetHeight>0&&e.scrollHeight>e.clientHeight+2&&['scroll','auto'].includes(getComputedStyle(e).overflowY));
         // WebView rounds CSS border widths down to a physical pixel.
         // At 150% a 5px transparent border measures 7/1.5 CSS pixels.
         window.checkInset=(raw,px)=>{
           const physical=parseFloat(raw)*devicePixelRatio;
           return Math.abs(physical-Math.floor(px*devicePixelRatio+1e-6))<.01||Math.abs(physical-Math.round(px*devicePixelRatio))<.01;
         };
         window.scrollSafe=()=>scrollParts().every(e=>{
          const s=p=>getComputedStyle(e,'::-webkit-scrollbar'+p);
          return getComputedStyle(e).scrollbarWidth==='none'||s('-button').display==='none'&&parseFloat(s('-thumb').borderRightWidth)>=4&&parseFloat(s('-thumb').minHeight)>=34
         })");
        await Visual("scroll-settings",1000,660);
        await CheckScrollPixels("settings");
        await Check3("all visible scrollbars","scrollParts().length>=2&&scrollSafe()");
        LogStep("metrics "+await JS("return scrollParts().map(e=>[e.className,devicePixelRatio,e.offsetWidth-e.clientWidth,getComputedStyle(e,'::-webkit-scrollbar-button').display,getComputedStyle(e,'::-webkit-scrollbar-thumb').borderRightWidth])"));
        await Check3("6px inset body and 5px navigation",@"
           [['.page-scroll',18,6],['.navscroll',14,5]].every(([q,size,inset])=>{
            const e=$(q),css=p=>getComputedStyle(e,'::-webkit-scrollbar'+p);
            return parseFloat(css('').width)===size&&checkInset(css('-thumb').borderRightWidth,inset)&&css('-button').display==='none'
           })");
        await Act("wide content fixture",@"const s=document.createElement('div');s.id='scroll-x-test';
          s.style.cssText='position:absolute;inset:60px auto auto 60px;width:220px;height:70px;overflow:auto';
          s.innerHTML='<div style=width:620px;height:32px></div>';desk.append(s);s.scrollLeft=9999");
        await Check3("horizontal no arrows and 6px inset",@"(()=>{
          const e=$('#scroll-x-test'),css=p=>getComputedStyle(e,'::-webkit-scrollbar'+p);
          return e.scrollLeft>0&&css('-button').display==='none'&&checkInset(css('-thumb').borderBottomWidth,6)&&parseFloat(css('').height)===18;
        })()");
        await Act("to end","$('#scroll-x-test').remove();for(const s of scrollParts())s.scrollTop=s.scrollHeight");
        await Visual("scroll-bottom");
        await CheckScrollPixels("bottom",true);
        await Check3("bottom available","scrollParts().every(s=>s.scrollTop>=s.scrollHeight-s.clientHeight-1)");
        await Act("sidebar list","$('[data-nav=setup]').click();all('.nav-groups button')[1].click()");
        await Visual("scroll-dialog",0,0);
        await Check3("dialog","scrollSafe()&&$('.nav-rules').scrollHeight>$('.nav-rules').clientHeight");
        await Act("scroll search","hide();runFind('а')");
        await Visual("scroll-search");
        await Check3("search","scrollSafe()");
        await Act("dark restored","hide();runFind('светлая тема');$('[data-quick-scheme=light]').click()");
        await Go("regionSettings");
        await Visual("scroll-light",778,626);
        await CheckScrollPixels("light");
        await Check3("light","scrollSafe()&&desk.classList.contains('light')");
        await Go("label");
        await Act("timer menu","qbtn('timer').click()");
        await Visual("scroll-delay");
        await Act("dark again","hide();runFind('темная тема');$('[data-quick-scheme=dark]').click()");
        await Go("gallery");
        await Act("open gallery help","navPress('F1','F1',{},document.body)");
        await Visual("scroll-help",640,516);
        await Check3("F1 help text and scroll","all('.section-help p').length===5&&!$('.section-help').innerText.includes('=>')&&scrollSafe()");
        await Act("close gallery help","hide()");
        await Check3("right timeline unchanged","!$('.g-timeline:not([hidden])')||getComputedStyle($('.g-results'),'::-webkit-scrollbar').display==='none'");
    }
 }
}
#endif
