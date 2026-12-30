#if PREVIEW_TEST
using System;
using System.Drawing;
using System.Globalization;
using System.Linq;
using System.IO;
using System.Threading.Tasks;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private void CheckSegmentGeometry(Action<bool,string> check,string tag){
        foreach(int dpi in new[]{96,120,144,168,192,216,240}){
            bool aligned=true;
            foreach(double radius in new[]{0,4,7.5,8,8.5,12,18})foreach(int density in new[]{80,96,100,120}){
                var style=ui.Copy();style.Set("radius",radius);style.Set("density",density);
                double factor=dpi/96d*style.Density;
                int P(double value)=>(int)Math.Round(value*factor);
                int border=P(4),curve=P(Math.Min(15,radius));
                aligned&=style.GroupRadius(factor)==curve&&style.ItemRadius(factor)==Math.Max(0,curve-border)&&
                    style.ControlRadius(factor)==P(8*(radius/10))&&P(style.Corner(12))==P(radius);
                for(int pos=-7;pos<=19;pos++)foreach(int count in new[]{2,3,4}){
                    var track=R(pos+20,pos,111+count,37);
                    var first=SegmentPixels(track,SegmentRect(track,0,count),factor);
                    var last=SegmentPixels(track,SegmentRect(track,count-1,count),factor);
                    aligned&=first.Top-P(track.Top)==border&&P(track.Bottom)-first.Bottom==border&&
                        first.Left-P(track.Left)==border&&P(track.Right)-last.Right==border&&
                        first.Top==last.Top&&first.Height==last.Height&&last.Left>first.Right;
                }
            }
            check(aligned,"concentric segment geometry at "+dpi+" DPI, 7 radii, 4 densities, 27 positions "+tag);
        }
    }
    private async Task CheckPopupGeometry(Action<bool,string> check,string tag,string dir){
        var saved=ui;
        try{
            foreach(var value in new[]{(0d,4),(4d,9),(8d,9),(8.5,12),(18d,16)}){
                var style=saved.Copy();
                style.Set("radius",value.Item1);style.Set("menuPad",value.Item2);
                PreviewMetrics(style);Refresh();
                string id="radius-"+style["radius"].ToString("0.#",CultureInfo.InvariantCulture)+"-"+tag;
                ProfileMenu();await Task.Delay(40);
                var menu=(DesktopMenu)popup;
                foreach(int index in new[]{0,menu.Items.Count-1}){
                    menu.Items[index].Select();menu.Refresh();
                    using(var bitmap=MenuFrame(menu)){
                        CheckMenuCorners(menu,bitmap,check,id+" row "+index);
                        int y=index==0?menu.Inset:bitmap.Height-menu.Inset-1,x=bitmap.Width/2;
                        int adjacent=index==0?y-1:y+1;
                        check(bitmap.GetPixel(x,y).ToArgb()!=c.card.ToArgb()&&bitmap.GetPixel(x,adjacent).ToArgb()==c.card.ToArgb(),
                            "hover begins at outermost inset pixel "+id+" row "+index);
                        if(index==0)bitmap.Save(Path.Combine(dir,id+".png"),System.Drawing.Imaging.ImageFormat.Png);
                    }
                }
                menu.Close();await Task.Delay(30);
            }
        }finally{popup?.Close();PreviewMetrics(saved);Refresh();}
    }
    private async Task CheckWindowDesign(Action<bool,string> check,Func<Func<bool>,Task> until,string dir,string tag){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        var items=files.Where(f=>f.Type==null).Take(2).ToArray();
        if(items.Length<2){
            Navigate("gallery");Refresh();await until(()=>!refreshActive&&files.Count>1);
            items=files.Where(f=>f.Type==null).Take(2).ToArray();
        }
        Navigate("look");await until(()=>look!=null&&!lookPending);Refresh();
        try{
            foreach(bool day in new[]{true,false}){
                ChangeLook("Mode",day?1:2);Refresh();
                string mode=(day?"light-":"dark-")+tag;
                check(c.light==day,"test palette "+mode);
                ProfileMenu();await Task.Delay(60);
                popup.Items[1].Select();popup.Refresh();
                using(var bitmap=MenuFrame(popup)){
                    InspectMenu(popup,bitmap,true,mode,check);
                    bitmap.Save(Path.Combine(dir,"profiles-"+mode+".png"),System.Drawing.Imaging.ImageFormat.Png);
                }
                popup.Close();await Task.Delay(40);
                foreach(bool pair in new[]{false,true}){
                    using(var viewer=new PhotoViewer(this,items[0],pair?items[1]:null,files)){
                        viewer.Show(this);await until(()=>viewer.Loaded);
                        foreach(int width in new[]{990,550}){
                            viewer.ClientSize=new Size(Px(width),Px(525));viewer.Refresh();
                            string id=(pair?"comparison-":"viewer-")+mode+"-"+width;
                            var buttons=viewer.Controls.OfType<DesktopButton>().Where(b=>b.Visible).ToArray();
                            check(buttons.Length>=8&&buttons.All(a=>viewer.ClientRectangle.Contains(a.Bounds)&&
                                !viewer.DisplayArea.IntersectsWith(a.Bounds)&&buttons.All(b=>a==b||!a.Bounds.IntersectsWith(b.Bounds))),
                                "button bounds and image area "+id);
                            int field=buttons.Single(b=>b.Name=="fit").Height;
                            check(buttons.All(b=>b.Segment?b.Height==field-2*Px(InterfaceValues.GroupInset):b.Height==field),
                                "shared button and segmented control heights "+id);
                            if(!pair&&width>600){
                                var copy=buttons.Single(b=>b.Name=="copy");var edit=buttons.Single(b=>b.Name=="edit");
                                check(copy.Width==edit.Width&&copy.Top==edit.Top&&copy.Font.Size==Face(14,false,"action").Size,
                                    "equal edit and copy dimensions and action font "+id);
                            }
                            using(var bitmap=new Bitmap(viewer.ClientSize.Width,viewer.ClientSize.Height))
                            using(var canvas=Graphics.FromImage(bitmap)){
                                IntPtr dc=canvas.GetHdc();bool captured;
                                try{captured=PrintWindow(viewer.Handle,dc,1);}finally{canvas.ReleaseHdc(dc);}
                                check(captured,"client "+id);
                                bitmap.Save(Path.Combine(dir,id+".png"),System.Drawing.Imaging.ImageFormat.Png);
                            }
                            if(!pair&&width==990){
                                var workArea=Screen.FromControl(this).WorkingArea;
                                viewer.Left=day?workArea.Left+Px(10):workArea.Right-viewer.Width-Px(6);
                                viewer.HandleKey(Keys.Apps);
                                var root=viewer.TestMenu;
                                var branch=root.Items.OfType<MenuItemView>().Single(i=>i.HasDropDownItems);
                                branch.Select();branch.ShowDropDown();await Task.Delay(80);
                                var nested=(ContextMenuStrip)branch.DropDown;
                                nested.Items[1].Select();nested.Refresh();root.Refresh();
                                check(root.Visible&&nested.Visible&&nested.Items.Count==3&&Screen.FromRectangle(nested.Bounds).WorkingArea.Contains(nested.Bounds),
                                    "copy choices open inside monitor "+mode);
                                var union=Rectangle.Union(root.Bounds,nested.Bounds);
                                union.Inflate(Px(24),Px(24));
                                using(var frame=new Bitmap(union.Width,union.Height)){
                                    using(var g=Graphics.FromImage(frame)){
                                        g.Clear(c.frame);
                                        foreach(var item in new[]{root,nested})using(var bitmap=MenuFrame(item)){
                                            CheckMenuCorners((DesktopMenu)item,bitmap,check,mode);
                                            g.DrawImageUnscaled(bitmap,item.Left-union.Left,item.Top-union.Top);
                                        }
                                    }
                                    frame.Save(Path.Combine(dir,"branch-"+mode+".png"),System.Drawing.Imaging.ImageFormat.Png);
                                }
                                root.Close();await Task.Delay(50);
                                check(!root.Visible&&!nested.Visible,"closing root dismisses submenu "+mode);
                            }
                        }
                        viewer.Close();
                    }
                }
            }
        }finally{popup?.Close();Navigate("label");Refresh();}
    }
    private async Task TestTuning(string tag,Action<bool,string> check,Action<string> say,
        Action<string> snap,Action<Keys> key,string dir){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        var initial=ui;
        var bounds=Bounds;
        CheckSegmentGeometry(check,tag);
        await CheckPopupGeometry(check,tag,dir);
        var expected=InterfaceValues.Parse("ShareY M1 · UI 1\nПараметры: text=95 density=96 stroke=0.6 radius=8 heading=25 side=13.5 action=13.5 popup=13.5 contrast=85 divider=0.6 arrow=1.2 dim=80 row=50 input=37 space=10 group=25 pad=25 toggle=36 cap=50 menuRow=41 menuTwo=67\n\nInter");
        check(initial.Same(expected)&&initial.Same(InterfaceValues.Parse(initial.Export())),"M1 Update 3 parameters, locale-independent export and import "+tag);
        var roles=InterfaceValues.Fields.Where(f=>f.Type).ToArray();
        var changedWeights=initial.Copy();
        foreach(var f in roles)changedWeights.Set(f.Key+"Weight",f.Weight==600?400:600);
        changedWeights=InterfaceValues.Parse(changedWeights.Export());
        check(roles.All(f=>changedWeights.Weight(f.Key,f.Weight==600)==(f.Weight==400)&&
            !initial.Weight(f.Key,false)&&initial.Weight(f.Key,true)),
            "explicit and inherited type weights survive a settings round trip "+tag);
        check(roles.Select(initial.Effective).SequenceEqual(new[]{13.3,14.25,12.35,15.2,23.75,12.83,12.83,12.83}),
            "type sizes include the 95% multiplier exactly once "+tag);
        foreach(var f in roles){
            bool bold=f.Weight==600;
            var font=Face((int)f.Default,bold,f.Key);
            var info=Realized(font);
            say("UI "+tag+" "+f.Key+" "+initial.Effective(f).ToString("0.##",CultureInfo.InvariantCulture)+
                " logical, "+font.Size+" physical, "+info.family+" "+info.weight);
            check(Math.Abs(font.Size-initial.Effective(f)*baseScale)<=.51&&info.weight==f.Weight,
                "realized type scale and weight "+f.Key+" "+tag);
        }
        var sourceFile=Path.Combine(Program.Profile,"interface-m1.txt");
        bool existed=File.Exists(sourceFile);
        try{
            Size=new Size((int)Math.Round(1176*baseScale),(int)Math.Round(886*baseScale));
            Navigate("settings");Refresh();await Task.Delay(100);Refresh();
            var originalBox=spots.Single(s=>s.id=="launch-info").r;
            check(originalBox.Height==50&&RowSpace()==10&&pad==25&&bar==50&&FieldHeight==37&&
                Math.Abs(rail*scale/baseScale-208)<1,"user row, gap, padding, header and sidebar at "+tag);
            key(Keys.Control|Keys.Alt|Keys.U);await Task.Delay(80);
            var panel=interfacePanel;
            check(panel!=null&&panel.Visible&&panel.OwnedForms.Length==0,"open tuning panel with focused shell shortcut "+tag);
            check(!panel.Modal&&panel.FormBorderStyle==FormBorderStyle.None&&
                panel.Controls.OfType<DialogHeader>().Count()==1&&Screen.FromControl(panel).WorkingArea.Contains(panel.Bounds),
                "modeless tuning panel with M1 header fits working area "+tag);
            void Shot(string part){
                panel.Refresh();
                using(var image=new Bitmap(panel.ClientSize.Width,panel.ClientSize.Height)){
                    using(var g=Graphics.FromImage(image)){
                        var dc=g.GetHdc();bool captured;
                        try{captured=PrintWindow(panel.Handle,dc,1);}finally{g.ReleaseHdc(dc);}
                        check(captured,"real tuning controls "+part+" "+tag);
                    }
                    if(part=="buttons-100"){
                        var first=panel.Controls.Find("tune-preset-0",true).Single();
                        var last=panel.Controls.Find("tune-preset-2",true).Single();
                        var strip=first.Parent;
                        var origin=panel.PointToClient(strip.PointToScreen(Point.Empty));
                        // At full rounding the four outside child corners are
                        // outside the capsule. A rectangular clear erases the rim.
                        bool intact=true;
                        foreach(int x in new[]{first.Left,last.Right-1})
                        foreach(int y in new[]{first.Top,first.Bottom-1}){
                            var actual=image.GetPixel(origin.X+x,origin.Y+y);
                            intact&=actual.ToArgb()!=first.BackColor.ToArgb();
                        }
                        check(intact,"preset end buttons preserve the rounded track "+tag);
                    }
                    image.Save(Path.Combine(dir,"tune-"+part+"-"+tag+".png"),System.Drawing.Imaging.ImageFormat.Png);
                }
            }
            Control Get(string name)=>panel.Controls.Find("tune-"+name,true).Single();
            void ClickButton(string name)=>((Button)Get(name)).PerformClick();
            var size=Bounds.Size;
            Shot("main");
            var slider=Get("text");
            void Drag(int msg,int horizontal){
                var position=new Point(slider.Width*horizontal/100,slider.Height*69/100);
                SendMessage(slider.Handle,msg,(IntPtr)(msg==0x202?0:1),(IntPtr)(position.X|(position.Y<<16)));
            }
            Drag(0x201,71);Drag(0x200,67);Drag(0x200,49);Drag(0x202,37);
            check(ui["text"]!=95&&Bounds.Size==size,"live drag keeps window geometry "+tag);
            double selection=ui["text"];
            ClickButton("back");
            check(ui.Same(initial)&&!Get("back").Enabled,"one drag, one undo "+tag);
            ClickButton("next");check(ui["text"]==selection,"redo drag "+tag);
            panel.Hold(true);check(ui.Same(initial),"hold Before "+tag);
            panel.Hold(false);check(ui["text"]==selection,"release Before "+tag);
            ClickButton("preset-1");Refresh();snap("general-update2-"+tag);
            check(ui.Original&&bar==54&&RowHeight(53)==53&&scale==baseScale&&Bounds.Size==size,
                "previous layout and stable bounds "+tag);
            ClickButton("preset-0");Refresh();snap("general-update3-"+tag);
            check(ui.Same(initial)&&spots.Single(s=>s.id=="launch-info").r==originalBox,"exact user default restored "+tag);
            slider=Get("buttonRound");
            check(ui.ButtonRadius(80,36,7)==7&&!ui.Export().Contains("buttonRound="),"automatic button corners "+tag);
            foreach(int amount in new[]{0,50,100}){
                Drag(0x201,amount);Drag(0x202,amount);
                Refresh();
                check(ui["buttonRound"]==amount&&ui.ButtonRadius(80,36,7)==amount*18/100&&
                    ui.ButtonRadius(24,48,7)==amount*12/100&&InterfaceValues.Parse(ui.Export()).Same(ui)&&
                    spots.Single(s=>s.id=="launch-info").r==originalBox,"button radius and round trip "+amount+" "+tag);
                Shot("buttons-"+amount);
            }
            ((Button)slider.Controls[0]).PerformClick();
            check(ui.Same(initial),"reset button corners "+tag);
            panel.Import("ShareY M1 · UI 1\nПараметры: text=81 bodyWeight=600 contrast=25 heading=26.5 tracking=0.25");
            Refresh();check(Realized(Face(14)).weight==600&&ui["text"]==81&&ui["heading"]==26.5,"paste valid field, type and weight set "+tag);
            var prior=ui;
            foreach(var bad in new[]{"density=0","text=Infinity","text=90 text=91","headingWeight=500","abc=5","stroke=NaN","text=99,3"}){
                panel.Import("ShareY M1 · UI 1\nПараметры: "+bad);
                check(ui.Same(prior),"reject invalid draft "+bad+" "+tag);
            }
            panel.Import(initial.Export());
            for(int i=1;i<InterfaceValues.Groups.Length;i++){
                panel.ShowGroup(i);Shot("group-"+i);
                if(i==1){
                    var row=Get("body");
                    var rows=row.Parent;
                    var clip=(Panel)rows.Parent;
                    var draft=initial.Copy();
                    draft.Set("body",16);draft.Set("bodyWeight",600);
                    panel.Change(draft);
                    ((Button)row.Controls[0]).PerformClick();
                    check(ui.Same(initial),"numeric button resets both size and weight "+tag);
                    panel.Undo(false);check(ui.Same(draft),"single reset can be undone "+tag);
                    panel.Undo(true);
                    void Wheel(int delta)=>SendMessage(row.Handle,0x20a,(IntPtr)(delta<<16),IntPtr.Zero);
                    for(int n=0;n<12;n++)Wheel(-120);
                    check(!clip.AutoScroll&&rows.Bottom==clip.Height&&rows.Top<0,"custom scroll reaches last slider "+tag);
                    Shot("type-bottom");
                    panel.ShowGroup(2);panel.ShowGroup(i);
                    row=Get("body");rows=row.Parent;
                    check(rows.Bottom==clip.Height,"switching groups preserves scroll "+tag);
                    for(int n=0;n<12;n++)Wheel(120);
                    check(rows.Top==0,"custom scroll returns to first slider "+tag);
                }
                foreach(var field in InterfaceValues.Fields.Where(f=>f.Group==InterfaceValues.Groups[i])){
                    var row=Get(field.Key);
                    check(row.Width>0&&row.Controls.Cast<Control>().All(b=>row.ClientRectangle.Contains(b.Bounds)),
                        "field bounds "+field.Key+" "+tag);
                }
            }
            Navigate("region");Refresh();
            foreach(bool maximum in new[]{false,true}){
                var v=new InterfaceValues();
                foreach(var f in InterfaceValues.Fields)v.Set(f.Key,maximum?f.Maximum:f.Minimum);
                panel.Change(v);Refresh();
                check(spots.All(s=>s.r.Width>0&&s.r.Height>0)&&Bounds.Size==size,"parameter endpoints "+maximum+" "+tag);
                panel.Change(initial);
            }
            panel.Change(InterfaceValues.Preset(2));Refresh();
            ClickButton("cancel");Refresh();
            check(interfacePanel==null&&ui.Same(initial)&&page=="region"&&File.Exists(sourceFile)==existed,
                "cancel after visiting another page keeps profile untouched "+tag);
            if(!existed){
                OpenInterfacePanel();interfacePanel.Change(InterfaceValues.Preset(2));interfacePanel.Save();
                check(InterfaceValues.Read().Same(InterfaceValues.Preset(2)),"atomic local preference round trip "+tag);
            }
        }finally{
            interfacePanel?.Close();
            if(!existed&&File.Exists(sourceFile))File.Delete(sourceFile);
            PreviewMetrics(initial);
            Bounds=bounds;Navigate("label");Refresh();
        }
    }
 }
}
#endif
