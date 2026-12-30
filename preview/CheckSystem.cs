#if PREVIEW_TEST
using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task SystemChecks(){
        await Go("settings");await KeyHelpers();
        await Check3("S04-03 application","$('[data-group=launch] .info-path')?.textContent.endsWith('ShareY Preview.exe')");
        await Act("expand launch","$('[data-group=launch]').open=true;$('[data-cfg-flag=startup]').click()");
        await Check3("S04-02 tray","$('[data-cfg-start=tray]')?.getAttribute('aria-checked')==='true'");
        await Act("set startup capture","$('[data-cfg-start=window]').click()");
        await Check3("open capture","$('[data-cfg-start=window]')?.getAttribute('aria-checked')==='true'");
        await Visual("auto",1090,768);
        Program.Send(Op.SystemInfo,1);
        await Check3("S04-04 known other copy","$('[data-group=launch]').innerText.includes('Preview 2')&&!!$('[data-info=replace]')");
        await Act("repair notice","$('[data-info=replace]').click()");
        await Check3("confirm both paths","all('.system-dialog strong').length===2&&$('.system-dialog').innerText.includes('Preview 2')");
        await Act("cancel","hide(false);$('[data-info=refresh]').click()");
        await Check3("no silent registration","!!$('[data-info=replace]')");
        await Act("accept simulated move","$('[data-info=replace]').click();$('[data-info=commit]').click()");
        await Check3("S04-04 moved","!$('[data-info=replace]')&&!!$('[data-cfg-start=tray]')");
        await Act("off","$('[data-cfg-flag=startup]').click()");
        await Check3("off again","!$('[data-cfg-start=tray]')");
        await Act("stats","runFind('диагностика');$('.results [data-lookup]').click();$('[data-info=measure]').click()");
        await Check3("S04-07/08 memory and empty sample","$('[data-group=stats]')?.open&&$('.desk-stats').innerText.includes('кодирования')&&/\\d+,\\d МБ/.test($('.desk-stats').innerText)");
        await Visual("stats",1088,766);
        await Act("transfer","$('[data-group=transfer]').open=true;window.beforeINI=['Folder','Keys','KeyMonitor','KeyRegion','Quality','Save','Copy'].map(k=>nativeApp.config()[k]);");
        qaIniFile=Path.Combine(catalog.Root,"preview-common.ini");
        string tmp=Path.Combine(catalog.Root,"preview-import.ini");
        var home=ReadOptions();
        await Act("export","$('[data-info=export]').click()");
        await Check3("S04-06 saved","notice.innerText.includes('сохранены в INI')");
        if(!File.Exists(qaIniFile)){LogStep("FAIL no export");return;}
        string exported=File.ReadAllText(qaIniFile);
        Verify("S04-06 excludes personal",exported.StartsWith("[Lite]")&&exported.Contains("Quality=")&&
            !new[]{"Folder","Key","Profile","Preset","Token","Account","Password","Start","ExpireDays"}.Any(k=>exported.Contains(k)));
        string prev=qaIniFile;qaIniFile=tmp;
        File.WriteAllText(tmp,"[Lite]\r\nFolder=C:\\Demo\r\nQuality=53\r\nKeys=1\r\nKeyRegion=12\r\n[Login]\r\nName=Skipped\r\n",Encoding.Unicode);
        await Act("preview import","$('[data-info=import]').click()");
        await Check3("S04-05 report","$('.system-dialog')?.innerText.includes('Пропущено 4')&&nativeApp.config().Quality===beforeINI[4]");
        await Visual("ini",790,632);
        await Act("confirm","$('[data-info=apply]').click()");
        await Check3("S04-05 accepted","nativeApp.number('Quality')===53&&['Folder','Keys','KeyMonitor','KeyRegion'].every((k,i)=>nativeApp.config()[k]===beforeINI[i])");
        File.WriteAllText(tmp,"[Lite]\r\nQuality=60\r\nCopy=0\r\nSave=0\r\n");
        await Act("invalid INI","$('[data-info=import]').click()");
        await Check3("invalid not applied","!layer.firstChild&&notice.innerText.includes('[Lite]')&&nativeApp.number('Quality')===53");
        File.WriteAllText(tmp,"[Lite]\r\nQuality=100\r\n");
        await Act("import full quality","$('[data-info=import]').click()");
        await Check3("S12-04 import available","!!$('[data-info=apply]')");
        await Act("import chosen","$('[data-info=apply]').click()");
        await Check3("S12-04 keep 100","nativeApp.number('Quality')===100&&tuning.jpeg===100");
        qaIniFile=prev;
        await Act("open exported settings","$('[data-info=import]').click()");
        await Check3("exported settings can be read","!!$('[data-info=apply]')");
        await Act("restore export","$('[data-info=apply]').click()");
        await Check3("S04-05 round trip","nativeApp.config().Quality===beforeINI[4]&&nativeApp.config().Keys==='0'");
        await Go("about");
        await Check3("S06-05 all license folders","all('.license-index span').length>30&&['WebView2','Plex','FFmpeg','Fugue'].every(t=>$('.license-index').textContent.includes(t))");
        await Visual("about",1110,836);
        foreach(string item in new[]{"author","data","program","licenses","icons","fonts"}){
            string value=item=="author"?"https://t.me/bodr1ng":item=="program"?Program.Home:Path.Combine(Program.Home,item=="icons"?"IconPacks":item);
            qaExternal="";
            await Act("internal target","$('[data-info="+item+"]').click()");
            await Task.Delay(100);Verify("S06-03/04/05 "+item,qaExternal.Equals(value,StringComparison.OrdinalIgnoreCase));
        }
        Verify("keep profile",home["Folder"]==ReadOptions()["Folder"]&&home["KeyRegion"]==ReadOptions()["KeyRegion"]);
    }
 }
}
#endif
