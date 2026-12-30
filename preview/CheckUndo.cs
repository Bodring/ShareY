#if PREVIEW_TEST
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task UndoChecks(){
        await Go("settings");await KeyHelpers();
        await Act("start undo",@"
          window.undoOld={tips:deskPages.prefs.settings.tips,folders:nativeApp.config().Folder,key:nativeApp.number('KeyRegion'),theme:nativeApp.number('Theme')};
          $('[data-cfg-flag=tips]').click()");
        await Check3("S01-08 toggle","deskPages.prefs.settings.tips!==undoOld.tips&&$('#notice button')");
        await Visual("undo",1000,680);
        await Act("CtrlZ","navPress('z','KeyZ',ctrl)");
        await Check3("S01-08 keyboard undo","deskPages.prefs.settings.tips===undoOld.tips");
        await Go("storage");
        await Act("two changes",@"
          window.oldFile={date:nativeApp.number('FileDate'),dir:nativeApp.number('FileDir')};
          choose('[data-cfg-id=dir]',oldFile.dir===4?5:4);choose('[data-cfg-id=date]',oldFile.date===2?3:2)");
        await Check3("S01-09 changed lines","!$('[data-reset-line=date]').hidden&&nativeApp.number('FileDate')!==oldFile.date&&nativeApp.number('FileDir')!==oldFile.dir");
        await Visual("file-undo",778,615);
        await Act("reset date only","$('[data-reset-line=date]').click()");
        await Check3("S01-09 only filename","nativeApp.number('FileDate')===0&&nativeApp.number('FileDir')!==oldFile.dir");
        await Act("undo date","$('#notice button').click()");
        await Check3("S01-09 restored date","nativeApp.number('FileDate')===(oldFile.date===2?3:2)&&nativeApp.number('FileDir')!==oldFile.dir");
        await Act("reset section","$('[data-cfg-reset]').click()");
        await Check3("S01-09 reset section","nativeApp.number('FileDate')===0&&nativeApp.number('FileDir')===0&&$('[data-cfg-reset]').dataset.undo==='true'");
        await Act("undo section","$('[data-cfg-reset]').click()");
        await Check3("S01-09 restore section","nativeApp.number('FileDate')!==oldFile.date&&nativeApp.number('FileDir')!==oldFile.dir");
        await Act("restore initial","navPress('z','KeyZ',ctrl);navPress('z','KeyZ',ctrl)");
        await Check3("S01-09 unrelated values","nativeApp.number('FileDate')===oldFile.date&&nativeApp.number('FileDir')===oldFile.dir&&undoOld.folders===nativeApp.config().Folder&&nativeApp.number('KeyRegion')===undoOld.key&&nativeApp.number('Theme')===undoOld.theme");
        await Go("regionSettings");
        await Act("continuous slider",@"
          window.oldDim=nativeApp.number('RegionDim');
          const d=$('[data-cfg-id=dim]');for(const v of [30,40,50]){d.value=v;d.dispatchEvent(new Event('input',{bubbles:true}))}
          d.dispatchEvent(new Event('change',{bubbles:true}))");
        await Check3("range changed","nativeApp.number('RegionDim')===50");
        await Act("undo range once","navPress('z','KeyZ',ctrl)");
        await Check3("S01-08 one undo per drag","nativeApp.number('RegionDim')===oldDim");
    }
 }
}
#endif
