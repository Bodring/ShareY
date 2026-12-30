#if PREVIEW_TEST
using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Drawing;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task TestCloud(Action<bool,string> check,Action<string> say,Action<string> snap,Func<Func<bool>,Task> wait){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA")||File.Exists(StoreFile))throw new InvalidOperationException("expected empty test storage");
        var old=Bounds;
        string path=Path.Combine(Program.Profile,"QA-out-"+Guid.NewGuid().ToString("N").Substring(0,9));
        string jobs=Path.Combine(Program.Profile,"uploads");
        string pwd=Guid.NewGuid().ToString("N");
        DestinationDraft Input(int kind,string address,string user="",string password="")=>new DestinationDraft{
            kind=kind,address=address,user=user,password=password,revision=destination?.version??""};
        DestinationDraft Current()=>Input(destination.kind,destination.address,destination.user);
        async Task Action(int op,DestinationDraft d,int mode=0){
            await wait(()=>!storeActive);
            int code=await Exchange(op,d,mode,true);check(code==0,"storage operation "+op+" mode "+mode);
            Refresh();
        }
        async Task WaitFor(Func<DestinationState,bool> done){
            for(int i=0;i<40;i++){
                await Task.Delay(200);await wait(()=>!storeActive);await Exchange(1,null,0,true);
                if(done(destination))return;
            }
            throw new TimeoutException("queue");
        }
        bool Invalid(DestinationDraft d){
            try{CheckDestination(d);return false;}catch{return true;}
        }
        try{
            Size=new Size(Px(1110),Px(790));Navigate("cloud");await wait(()=>destination!=null&&!storeActive);Refresh();
            check(!destination.Exists&&!CloudActive&&storageTimer==null,"S15-01 local default, no idle cloud polling");
            snap("cloud-local");
            check(providerOrder.All(k=>spots.Any(s=>s.id==(k==0?"connection":"connection-"+k)&&s.name==Provider(k))),
                "local setup offers each provider directly");
            using(var dialog=new ConnectionForm(this){Opacity=0}){
                void Shot(string key){
                    dialog.Refresh();
                    using(var bmp=new Bitmap(dialog.ClientSize.Width,dialog.ClientSize.Height))
                    using(var g=Graphics.FromImage(bmp)){
                        var dc=g.GetHdc();bool captured;
                        try{captured=PrintWindow(dialog.Handle,dc,1);}finally{g.ReleaseHdc(dc);}
                        check(captured&&dialog.InspectLayout(),"cloud fields, action heights and spacing "+key);
                        bmp.Save(Path.Combine(Program.Home,"..","qa",key+".png"),System.Drawing.Imaging.ImageFormat.Png);
                    }
                }
                dialog.Show(this);dialog.Refresh();
                var address=(TextBox)dialog.Controls.Find("address",true).Single();
                var user=(TextBox)dialog.Controls.Find("user",true).Single();
                var password=(TextBox)dialog.Controls.Find("password",true).Single();
                int compact=dialog.ClientSize.Height;
                Shot("cloud-folder");
                check(dialog.InspectValidation()=="address","empty sync address targets the address field");
                dialog.InspectProvider(4);dialog.Refresh();
                var menu=dialog.InspectMenu();
                check(menu!=null&&menu.Visible&&menu.Items.OfType<MenuItemView>().Count(i=>i.Checked)==1,
                    "F4 opens the same drop-down as other settings, one active provider");
                menu.Items.OfType<MenuItemView>().Single(i=>i.Text==Provider(9)).PerformClick();menu.Close();
                check(dialog.Kind==9&&dialog.HasPathField,"provider menu changes fields");dialog.InspectProvider(4);
                check(dialog.Kind==4&&dialog.HasPasswordField&&dialog.PasswordMasked&&!dialog.HasPathField,"S15-05 Mail password masked");
                check(dialog.ClientSize.Height>compact,"connection editor removes unused rows");
                address.Text="/ShareY";user.Text="demo@example.invalid";
                Shot("cloud-mail");
                var beforeError=dialog.Bounds;
                check(dialog.InspectValidation()=="password","missing provider password focuses the password field");
                user.Text="demo";
                check(dialog.InspectValidation()=="user","invalid email targets the account field");
                check(dialog.Bounds==beforeError,"single-line validation keeps the dialog and footer in place");
                Shot("cloud-error");
                user.Text="demo@example.invalid";password.Text=pwd;
                check(dialog.InspectValidation()==null,"valid draft only, no connection action");
                dialog.InspectProvider(3);
                check(!password.CanUndo&&password.Text==""&&!user.Visible,"provider change clears password and undo history");
                address.Text="http://example.invalid";
                check(dialog.InspectValidation()=="address","custom endpoint requires HTTPS");
                dialog.InspectProvider(9);check(dialog.HasPathField&&!dialog.HasPasswordField,"S15-07 rclone path only in rclone mode");
                address.Text="drive:Screenshots";
                check(dialog.InspectValidation()=="user","missing rclone executable directs to local file picker");
                Shot("cloud-rclone");
                dialog.InspectProvider(0);check(!dialog.HasPathField&&!dialog.HasPasswordField,"sync folder has no password or binary picker");
                dialog.Close();
            }
            var previous=Size;
            Size=new Size(Px(610),Px(410));
            using(var small=new ConnectionForm(this,4){Opacity=0}){
                small.Show(this);
                ((TextBox)small.Controls.Find("user",true).Single()).Text="demo@example.invalid";
                check(small.Kind==4&&small.InspectValidation()=="password"&&small.InspectLayout(),
                    "small owner opens Mail directly and scrolls to the invalid control and error");
                check(small.InspectFieldScroll(),"M1 field scroll keeps the footer fixed and reveals focused provider");
                small.Close();
            }
            Size=previous;
            check(!File.Exists(StoreFile),"cancelled setup leaves no configuration");
            string mail=StoreAddress(4,"ShareY");
            check(mail=="https://webdav.cloud.mail.ru/ShareY"&&Invalid(Input(4,mail,"not-email",pwd))&&
                Invalid(Input(4,"https://example.invalid/","test@example.invalid",pwd))&&
                Invalid(Input(4,mail,"test@example.invalid")),"S15-05 address, Mail host and password required");
            check(Invalid(Input(9,"drive:shots",@"C:\wrong.exe"))&&Invalid(Input(9,"drive:../shots",Path.Combine(path,"rclone.exe")))&&
                Invalid(Input(9,"drive:shots",Path.Combine(path,"rclone.exe"))),"S15-07 missing executable, wrong name and invalid remote rejected");
            check(Invalid(Input(3,"https://fake.invalid/x?q=value","",pwd))&&Invalid(Input(3,"http://fake.invalid/x","",pwd))&&
                Invalid(Input(2,"https://name:secret@fake.invalid/","test",pwd))&&TargetName(3,"https://fake.invalid/private/")=="fake.invalid",
                "S15-08 HTTPS only, no embedded credentials, confirmation shows host");
            check(Invalid(Input(0,catalog.Root))&&Invalid(Input(0,Path.Combine(catalog.Root,"again")))&&Invalid(Input(0,"not-a-path")),
                "S15-03 gallery and copy folder must differ");
            foreach(int provider in new[]{0,5,6,7,8})CheckDestination(Input(provider,path));
            check(Provider(5)=="Google Drive"&&Provider(6)=="OneDrive"&&Provider(7)=="Dropbox"&&Provider(8)=="MEGA","S15-06 legacy sync providers");
            var demo=Input(4,mail,"qa@example.invalid",pwd);
            await Action(6,demo);
            using(var edit=new ConnectionForm(this){Opacity=0}){
                edit.Show(this);
                check(edit.InspectSecretHint&&edit.InspectValidation()==null,"same recipient keeps the stored secret without revealing it");
                ((TextBox)edit.Controls.Find("user",true).Single()).Text="other@example.invalid";
                check(!edit.InspectSecretHint&&edit.InspectValidation()=="password","new recipient cannot reuse the old password or hint");
                edit.Close();
            }
            var file=File.ReadAllBytes(StoreFile);
            string log=Path.Combine(Program.Profile,"qa-errors.txt");
            check(destination.mode==0&&destination.kind==4&&destination.HasSecret&&destination.address==mail&&
                !Encoding.ASCII.GetString(file).Contains(pwd)&&!Encoding.Unicode.GetString(file).Contains(pwd)&&
                (!File.Exists(log)||!File.ReadAllText(log).Contains(pwd)),
                "S15-05 disabled Mail profile stored without a plaintext credential");
            check(!Invalid(Current())&&Invalid(Input(4,mail,"different@example.invalid")),"reuse secret only for same identity");
            bool caught=false;
            try{await Exchange(6,demo);}catch(ApplicationException){caught=true;}
            check(caught,"stale connection revision cannot overwrite newer settings");
            await Action(6,Input(1,StoreAddress(1,"qa"),"qa-user",pwd));
            check(destination.kind==1&&destination.HasSecret&&destination.mode==0,"S15-04 saved Yandex template stays disabled");
            await Action(6,Input(2,"https://example.invalid/captures/","qa-user",pwd));
            check(destination.kind==2&&destination.HasSecret&&destination.mode==0,"saved WebDAV stays disabled");
            await Action(6,Input(3,"https://example.invalid/private","",pwd));
            check(destination.kind==3&&destination.Name=="example.invalid"&&destination.HasSecret,"custom server secret not returned");
            await Action(6,Input(0,path));
            check(!CloudActive&&!Directory.Exists(path)&&!destination.HasSecret,"S15-10 saving credentials does not send, create folder or activate");
            await Action(7,Current(),2);check(CloudActive&&destination.mode==2,"dual destination");
            await Action(2,Current());check(!CloudActive&&destination.Exists,"disable without losing destination");
            await Action(7,Current(),1);check(CloudActive&&destination.mode==1,"cloud-only, synthetic local destination");
            Navigate("label");Refresh();
            check(spots.Any(s=>s.id=="recipient"&&s.name.Contains(path)),"active recipient visible before capture");
            using(var proc=Process.Start(new ProcessStartInfo(Path.Combine(Program.Home,"engine","LiteCapture.exe"),"--preview-queue-fixture"){
              WorkingDirectory=Program.Home,UseShellExecute=false,CreateNoWindow=true,WindowStyle=ProcessWindowStyle.Hidden})){
                check(await Task.Run(()=>proc.WaitForExit(10000))&&proc.ExitCode==0,"synthetic 20x12 queue input");
            }
            await WaitFor(state=>state.failed==1&&state.active==0);
            string pending=Path.Combine(jobs,"pending");
            check(Directory.EnumerateFiles(pending,"*.png").Count()==1&&destination.last!=1,"S15-02 pending copy remains after failure");
            Navigate("cloud");Refresh();snap("cloud-failure");
            Directory.CreateDirectory(path);await Action(5,Current());await WaitFor(state=>state.failed==0&&state.active==0&&state.last==1);
            check(File.Exists(Path.Combine(path,"Queue-Test.png"))&&!Directory.EnumerateFiles(pending,"*.png").Any(),
                "S15-11 explicit retry reaches same recipient and removes only confirmed temporary file");
            await Action(3,Current());
            using(var image=Image.FromFile(Path.Combine(path,"ShareY-test.png")))check(image.Width==100&&image.Height==56,"S15-09 only dedicated demonstration PNG");
            var buffer=new byte[16384];
            using(var stop=new ManualResetEvent(true))check(StoreCall(buffer,3,2,0,1,new int[3],stop)==12,"pre-cancelled test cannot start");
            await Action(2,Current());await Action(4,Current());
            check(!File.Exists(StoreFile)&&!CloudActive&&File.Exists(Path.Combine(path,"Queue-Test.png")),"remove connection leaves delivered copies in place");
            say("No live service, account, external program or network used");
        }finally{
            if(File.Exists(StoreFile)&&!storeActive&&destination!=null&&destination.version==DestinationVersion())await Exchange(4,Current());
            Navigate("label");Bounds=old;Refresh();
        }
    }
 }
}
#endif
