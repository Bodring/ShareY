#if PREVIEW_TEST
using System;
using System.Drawing;
using System.IO;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task LanguageChecks(){
        await KeyHelpers();
        await Act("international test",@"
         window.collected=new Set();
         window.readLabels=()=>{
          const scope=desk.querySelector('.work-page')||desk.querySelector('.h-scroll');
          for(const root of [scope,$('.rail'),$('.titlebar'),$('#layer')]){
           if(!root)continue;
           const walk=document.createTreeWalker(root,NodeFilter.SHOW_TEXT|NodeFilter.SHOW_ELEMENT);
           while(walk.nextNode()){
            const n=walk.currentNode,el=n.nodeType===1?n:n.parentElement;
            if(!el||el.closest('pre,kbd,.g-caption,.vx-name,.type-specimen,[data-window-title],[translate=no],.match-file,textarea,option[data-file]'))continue;
            const values=n.nodeType===1?['aria-label','title','placeholder','alt','aria-description'].map(k=>n.getAttribute(k)):[n.textContent];
            for(const label of values){
             if(label&&/[а-яё]/i.test(label)&&!/[\\\/]/.test(label)&&!/\.(?:png|jpeg|jpg|mp4|gif|ini|exe|bmp)/i.test(label)){
              const txt=label.trim().replace(/\s+/g,' ');
              if(txt.length>0&&txt.length<350)collected.add(txt);
             }
            }
           }
          }
         };
         window.languageTo=n=>{const b=$('[data-appearance=language]');b.value=n;b.dispatchEvent(new Event('change',{bubbles:true}));};
         window.land=id=>deskPages.go(id,{focus:false,force:true});
         window.overflowText=()=>all('.work-page .pcmd,.work-page .switch-group button,.work-page .config-row>div,.page-title h1,.rail button,.j-quick button,.j-output .source-name,.j-pref,.g-tools,.page-footer button,.page-dialog .pcmd').filter(e=>e.offsetHeight&&e.scrollWidth>e.clientWidth+3&&getComputedStyle(e).textOverflow!=='ellipsis').map(e=>[e.innerText.slice(0,48),e.scrollWidth-e.clientWidth]);");
        foreach(var lang in new[]{1,2,3,4,5,0}){
            await Go("look");
            await Act("choose "+lang,"languageTo("+lang+")");
            await Act("save "+lang,"$('[data-look=save]').click()");
            await Check3("native language "+lang,"+nativeApp.config().LanguageId==="+lang+"&&i18n.id()==="+lang);
            await Go("label");
            if(lang==0)break;
            ClientSize=new Size(ScalePx(lang==1?1100:780),ScalePx(700));
            await Visual("lang-"+lang);
            await Act("safe filename","const a=document.createElement('b');a.className='g-name';a.textContent='Захват';a.id='name-check';a.hidden=true;desk.append(a)");
            await Check3("keep names","$('#name-check').textContent==='Захват'");
            await Act("clear","$('#name-check').remove()");
            await Act("capture F1","focusExampleHelp()");
            await Act("close capture F1","readLabels();hide()");
            await Act("bridge","runFind(i18n.t('Галерея'));");
            await Check3("find gallery","!!$('.results [data-act=gallery]')");
            await Act("dismiss","readLabels();hide();");
            await Act("localized help",@"
              for(const [k,hint] of Object.entries(why)){
               for(const text of hint.slice(0,2)){
                if(/[а-яё]/i.test(i18n.t(text)))collected.add(text);
               }
              }
              window.checkTip=b=>{
               if(!b||!b.offsetWidth)return;
               showContext(b,true);if(tipBox.hidden)return;
               const r=tipBox.getBoundingClientRect(),d=desk.getBoundingClientRect();
               if(r.left<d.left||r.top<d.top||r.right>d.right||r.bottom>d.bottom)collected.add('overflow '+b.dataset.act);
               if(/[а-яё]/i.test(tipBox.innerText))collected.add(tipBox.innerText);
               hideContext();
              };
              for(const k of ['area','format','timer','repeat','profile','pipette','display','cursor','mode','dest'])checkTip(qbtn(k));
              qbtn('format').click()");
            await Check3("reset tooltip matches JPEG","$('[data-fmt=reset]')&&describe($('[data-fmt=reset]'))[1].includes(exportDefaults().jpeg)");
            await Act("format tooltip","checkTip($('[data-fmt=reset]'));if(beforeFormat)stopDrawer(false,false)");
            await Act("translated no results","runFind('qxyz789000')");
            await Act("no results labels","readLabels();hide()");
            await Act("scan labels",@"
             window.langProblems=[];readLabels();");
            foreach(var page in new[]{"label","settings","regionSettings","after","binds","look","quality","storage","colors","video","about","record","gallery"}){
                if(page=="quality"){
                    await Act("quality","qbtn('label')?.click();if(!layer.firstChild&&deskPages.current()==='label')qbtn('format')?.click()");
                }else await Go(page);
                if(page=="look"&&lang==1){
                    await Act("scan custom","$('[data-look=palette]').click();");
                    await Act("scan dialog","readLabels();hide();$('[data-look=packs]').click()");
                    await Act("scan packs","readLabels();hide();");
                }
                await Act("scan "+page,"readLabels();const list=overflowText();if(list.length)langProblems.push(['"+page+"',list.slice(0,8)]);");
                if(page=="binds"){
                    foreach(var tab in new[]{"files","video","draw","main"}){
                        await Act("bindings "+tab,"$('[data-cfg-keys="+tab+"]').click()");
                        await Act("bindings labels","readLabels()");
                    }
                }
                if(page=="record"||page=="gallery"||page=="settings"||page=="look"){
                    await Act("F1 "+page,"navPress('F1','F1',{},document.body)");
                    await Check3("F1 help "+page,"$('.section-help p')&&!$('.section-help').innerText.includes('=>')");
                    await Act("F1 labels","readLabels();hide(false)");
                }
                if(page=="gallery"){
                    await Act("sort dialog","$('[data-g-menu=sort]').click()");
                    await Act("calendar","readLabels();hide();$('[data-g=date]').click()");
                    await Act("months","readLabels();$('[data-cal-year]').click()");
                    await Act("context menu","readLabels();hide();$('[data-g-pick]').dispatchEvent(new MouseEvent('contextmenu',{clientX:270,clientY:200,bubbles:true,cancelable:true}))");
                    await Act("more","readLabels();$('.file-menu [data-g-more]').click()");
                    await Act("recycle dialog","readLabels();$('[data-g-cmd=recycle]').click()");
                    await Check3("localized confirmation","!!$('#send-to-bin')");
                    await Act("cancel delete","readLabels();document.activeElement.click();$('[data-g-tab=folders]').click()");
                    await Act("create","readLabels();$('[data-g=create]').click()");
                    await Act("back to gallery","readLabels();hide(false);$('[data-g-tab=all]').click()");
                }
                if(page=="quality")await Act("close format","if(beforeFormat)stopDrawer(false,false)");
            }
            await Act("view image",@"window.vax=k=>$('[data-vx='+k+']');
               const f=files.find(f=>f.name==='Рассвет.jpg')||files.find(f=>!f.type);
               deskPages.viewer.open(f,[f]);");
            await Check3("translated viewer","!!vax('edit')");
            await Act("view menu","readLabels();vax('actions').click()");
            await Act("edit image","readLabels();vax('actions').click();vax('edit').click()");
            await Check3("translated markup","!!vax('tools-all')");
            await Act("annotation tools","readLabels();vax('tools-all').click()");
            if(lang==2)await Visual("lang-tools");
            await Act("annotation style","readLabels();vax('tools-all').click();vax('style').click()");
            await Act("export menu","readLabels();vax('style').click();vax('save-options').click()");
            await Act("finish editor","readLabels();vax('save-options').click();vax('cancel-edit').click()");
            await Check3("back to viewer","!!vax('close')");
            await Act("close image","vax('close').click()");
            LogStep("layout lang "+lang+" "+await JS("return langProblems"));
            await Check3("no overflow "+lang,"langProblems.length===0");
        }
        await Check3("no stray untranslated page labels","[...collected].every(s=>s==='Русский'||s.includes('Заметки.txt — Блокнот'))");
        File.WriteAllText(Path.Combine(QA,"missing-languages.txt"),json.Deserialize<string>(await JS("return [...collected].sort().join('\\n')")));
        await Go("look");await Act("restore original font","$('[data-look=reset]').click();$('[data-look=save]').click()");
        await Check3("restored RU","+nativeApp.config().LanguageId===0&&+nativeApp.config().FontIndex===11");
    }
 }
}
#endif
