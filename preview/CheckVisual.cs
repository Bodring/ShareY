#if PREVIEW_TEST
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using Microsoft.Web.WebView2.Core;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task Visual(string name,int width=0,int height=0,bool export=false){
        if(width>0)ClientSize=new Size(ScalePx(width),ScalePx(height));
        await Task.Delay(305);
        string report=await JS(@"const issues=[];
          const visible=e=>e.checkVisibility({visibilityProperty:true,opacityProperty:true})&&e.getClientRects().length;
          const work=document.querySelector('.stage');const frame=desk.getBoundingClientRect();
          for(const e of document.querySelectorAll('#app .page-width, #app .page-scroll,.config-row,.config-part,.nav-top,.stage,.dialog,.page-dialog-acts,.j-output,.j-choices,.g-nav,.g-tools,.rec-strip,.bar-header,.config-nav,.page-title,.pop, .layout-option,.look-row, .rec-tools, #layer .config-row, #layer .pv-entry')){
            if(!visible(e))continue;
            const r=e.getBoundingClientRect();
            if(e.scrollHeight-e.clientHeight>=2&&/^(scroll|auto)$/.test(getComputedStyle(e).overflowY)&&getComputedStyle(e).scrollbarWidth!=='none'){
              const part=name=>getComputedStyle(e,'::-webkit-scrollbar-'+name);
              if(part('button').display!=='none'||parseFloat(part('thumb').borderRightWidth)*devicePixelRatio+.01<Math.floor(5*devicePixelRatio))issues.push(['scroll arrows or inset',e.className]);
            }
            if(r.width>4&&e.scrollWidth>e.clientWidth+3)issues.push([e.className,'scroll',e.scrollWidth-e.clientWidth]);
            if(r.left<frame.left-1||r.right>frame.right+1)issues.push([e.className,'edge',Math.round(r.left),Math.round(r.right)]);
          }
          for(const e of document.querySelectorAll('.nav-editor,.source-dialog')){
            if(e.clientHeight+2<e.scrollHeight&&e.querySelector('.scroll'))issues.push(['nested-scroll',e.scrollHeight-e.clientHeight]);
          }
          for(const e of document.querySelectorAll('#layer .page-select select')){
            if(getComputedStyle(e).appearance!=='none')issues.push(['double-chevron']);
          }
          return [innerWidth,innerHeight,issues.slice(0,6)]");
        LogStep("review "+name+" "+report);
        var metrics=await JS(@"const e=document.querySelector('#app[data-screen=label] .j-head h1, .work-page .page-title h1');
            if(!e)return [];const rect=e.getBoundingClientRect();
            return [Math.round(rect.left),Math.round(rect.top),Math.round(rect.bottom),getComputedStyle(e).fontSize,document.querySelector('.header-input')?.placeholder]");
        LogStep("origin "+name+" "+metrics);
        if(report.StartsWith("\"ERR")||!report.EndsWith(",[]]"))LogStep("LAYOUT "+name+" "+report);
        using(var stream=new MemoryStream()){
            await Browser.CapturePreviewAsync(CoreWebView2CapturePreviewImageFormat.Png,stream);
            stream.Position=0;
            using(var img=Image.FromStream(stream)){
                int w=(int)Math.Round(img.Width*96.0/GetDpiForWindow(Handle)),h=(int)Math.Round(img.Height*96.0/GetDpiForWindow(Handle));
                using(var bmp=new Bitmap(w,h))
                using(var g=Graphics.FromImage(bmp)){
                    g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
                    g.PixelOffsetMode=System.Drawing.Drawing2D.PixelOffsetMode.HighQuality;
                    g.DrawImage(img,0,0,w,h);
                    bmp.Save(Path.Combine(QA,"ui-"+name+".png"),ImageFormat.Png);
                }
            }
        }
        if(export){
            var root=await JS(@"const clone=document.documentElement.cloneNode(true);clone.querySelectorAll('script').forEach(s=>s.remove());
            clone.querySelectorAll('img').forEach(i=>{if(i.getAttribute('src')?.startsWith('/'))i.removeAttribute('src')});
            return '<!doctype html>'+clone.outerHTML");
            File.WriteAllText(Path.Combine(QA,name+".html"),json.Deserialize<string>(root));
        }
    }
    private async Task Visuals(){
        foreach(var size in new[]{1090,778,590}){
            int height=size==590?520:size==778?626:770;
            foreach(var screen in new[]{"label","storage","regionSettings","video","colors","after","record","gallery","binds","settings","look","about"}){
                await Go(screen);await Visual(screen+"-"+size,size,height,screen=="label"&&size==1090);
                if(screen=="storage"){
                    await Act("show delivery","$('[data-cloud=manage]').click()");
                    await Visual("delivery-panel-"+size);
                    await Act("connect","const n=$('[data-cloud-kind]');n.value=2;n.dispatchEvent(new Event('change'))");
                    await Visual("delivery-input-"+size);
                    await Act("back","hide(false)");
                    await Act("age","$('[data-pv=expiry]').click()");
                    await Visual("retention-"+size);
                    await Act("close","hide(false)");
                }
            }
        }
        await Go("label");
    }
 }
}
#endif
