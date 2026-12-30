#if PREVIEW_TEST
using System.IO;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task ServiceChecks(){
        if(File.Exists(StoreFile))throw new InvalidDataException();
        await Go("storage");await KeyHelpers();
        await Act("open services",@"
          window.pickService=n=>choose('[data-cloud-kind]',String(n));
          window.fieldService=(n,value)=>{let input=$('[data-cloud-input='+n+']');input.value=value;input.oninput()};
          $('[data-cloud=manage]').click();pickService(1)");
        await Check3("S15-04 preset","$('[data-cloud-input=address]').value==='https://webdav.yandex.ru/'&&$('[data-cloud-input=password]').type==='password'&&$('[data-cloud=save]').disabled");
        await Act("local validation","fieldService('user','example');fieldService('password','demo_only');fieldService('address','https://example.invalid')");
        await Check3("Yandex host check","$('[data-cloud=test]').disabled&&$('[data-cloud=save]').disabled");
        await Act("WebDAV","pickService(2)");
        await Check3("S15-04 previous login cleared","!$('[data-cloud-input=password]').value&&!$('[data-cloud-input=user]').value");
        await Act("WebDAV folder","fieldService('user','example');fieldService('password','demo_only');fieldService('address','https://example.invalid/captures/')");
        await Check3("S15-04 test available","!$('[data-cloud=test]').disabled");
        await Visual("webdav",1090,770);
        await Act("provider prompts","window.known=cloudUI.state().suggestions;cloudUI.state().suggestions={5:'G:\\\\Google Drive',6:'D:\\\\OneDrive',7:'D:\\\\Dropbox',8:'D:\\\\MEGA'}");
        foreach(int id in new[]{5,6,7,8}){
            await Act("provider "+id,"pickService("+id+")");
            await Check3("S15-06 sync directory "+id,"$('[data-cloud-input=address]').value===cloudUI.state().suggestions["+id+"]&&!!$('[data-cloud=browse]')&&!$('[data-cloud-input=password]')");
        }
        await Act("server","cloudUI.state().suggestions=known;pickService(3);fieldService('password','demo_only');fieldService('address','https://example.invalid/a?key=demo_only')");
        await Check3("S15-08 query not allowed","$('[data-cloud=test]').disabled&&!$('.delivery-dialog').innerText.includes('demo_only')");
        await Act("test prompt only","fieldService('address','https://example.invalid/private-endpoint');$('[data-cloud=test]').click()");
        await Check3("S15-08 only host disclosed","$('.delivery-dialog').innerText.includes('example.invalid')&&!/demo_only|private-endpoint/.test($('.delivery-dialog').outerHTML)&&!!$('[data-cloud=confirm]')");
        await Act("cancel confirmation","$('[data-cloud=back]').click()");
        await Check3("test cancel retains draft","$('[data-cloud-input=password]').type==='password'&&$('[data-cloud-input=password]').value==='demo_only'&&!cloudUI.state().exists");
        await Act("dismiss without delivery","hide(false)");
        Verify("no destination written",!File.Exists(StoreFile));
    }
 }
}
#endif
