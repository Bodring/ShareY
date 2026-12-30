using System;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private sealed class RangeValue {
        internal string Key,Name;
        internal Rectangle Track;
        internal int Low,High,Current;
        internal Action<int> Commit;
        internal bool Ratio;
        internal int Clamp(int n)=>Math.Max(Low,Math.Min(High,n));
        internal int Position(int x)=>Clamp((int)Math.Round(Low+(High-Low)*(x-(double)Track.Left)/Track.Width));
    }
    private sealed class NumberInput:TextBox {
        internal RangeValue Range;
        internal string Id,Page,Warning;
        internal object Context;
        internal bool TryValue(out int value)=>
            int.TryParse(Text,System.Globalization.NumberStyles.None,System.Globalization.CultureInfo.InvariantCulture,out value)&&
            Text.Length<MaxLength&&value>=Range.Low&&value<=Range.High;
    }
    private NumberInput numberInput;
    private object NumberContext(RangeValue range)=>range.Key=="Scale"?(object)look:outputDraft;
    private bool NumberIsCurrent(){
        var edit=numberInput;
        if(edit?.Parent==null||!ready||closing||drawer||page!=edit.Page||NumberContext(edit.Range)!=edit.Context)return false;
        var target=spots.Find(s=>s.id==edit.Id);
        return target!=null&&target.enabled&&content.Contains(target.r)&&D(target.r)==edit.Parent.Bounds&&
            (edit.Range.Key=="Scale"?Editing&&!look.before&&Value("Scale",100)==edit.Range.Current:Output(edit.Range.Key)==edit.Range.Current);
    }
    private void ClearNumberWarning(NumberInput edit){
        if(notice!=edit.Warning)return;
        notice="";noticeTimer?.Stop();RedrawStatus();
    }
    private void CancelNumberEdit(){
        var edit=numberInput;
        if(edit==null)return;
        numberInput=null;
        ClientSizeChanged-=CloseOnResize;
        ClearNumberWarning(edit);
        var frame=edit.Parent;
        if(edit.ContainsFocus)ActiveControl=null;
        if(frame!=null){var bounds=frame.Bounds;frame.Dispose();Invalidate(bounds);}
        else edit.Dispose();
    }
    private void CloseOnResize(object sender,EventArgs e)=>CancelNumberEdit();
    private bool AcceptNumber(){
        if(!NumberIsCurrent()){CancelNumberEdit();return false;}
        var edit=numberInput;
        if(!edit.TryValue(out int value)){
            edit.SelectAll();Notice(edit.Warning,true);return false;
        }
        var range=edit.Range;
        CancelNumberEdit();
        try{if(value!=range.Current)range.Commit(value);return true;}
        catch(Exception ex){Problem(ex);return false;}
    }
    private bool NumberSave(Spot target)=>target?.enabled==true&&
        target.id==(numberInput.Range.Key=="Scale"?"save-look":"format-save");
    private bool NumberMouseDown(MouseEventArgs e){
        var target=At(Logical(e.Location));
        if(e.Button==MouseButtons.Left&&NumberSave(target)){
            // Wait for release on this same button. Applying a zoom first
            // would move a different action under the captured pointer.
            keyFocus=false;pressed=target.id;Invalidate();return true;
        }
        CancelNumberEdit();return false;
    }
    private bool EditNumberKey(Keys key){
        switch(key){
            case Keys.Escape:CancelNumberEdit();return true;
            case Keys.Enter:AcceptNumber();return true;
            case Keys.Tab:case Keys.Shift|Keys.Tab:return !AcceptNumber();
            case Keys.Up:case Keys.Down:
                var edit=numberInput;
                if(edit.TryValue(out int n))edit.Text=edit.Range.Clamp(n+(key==Keys.Up?1:-1)).ToString();
                edit.SelectAll();return true;
            case Keys.Control|Keys.K:case Keys.Control|Keys.Alt|Keys.U:
            case Keys.Alt|Keys.D0:case Keys.Alt|Keys.NumPad0:CancelNumberEdit();break;
        }
        return false;
    }
    private RangeValue activeRange;
    private int Adjusted(string key)=>activeRange!=null&&activeRange.Key==key?activeRange.Current:Output(key);
    private void SetRange(Point p,bool finish=false){
        var a=activeRange;
        if(a==null)return;
        a.Current=a.Position(p.X);
        if(a.Ratio)a.Commit(a.Current);
        if(finish){
            activeRange=null;pressed=null;Capture=false;
            try{if(!a.Ratio&&a.Current!=Output(a.Key))a.Commit(a.Current);}catch(Exception e){Problem(e);}
        }
        Invalidate();
    }
    private bool RangeKey(Keys key){
        var a=activeRange;
        if(a!=null&&key==Keys.Escape){activeRange=null;pressed=null;Capture=false;Invalidate();return true;}
        if(focusId==null||search.Focused)return false;
        a=spots.Find(s=>s.id==focusId)?.range;
        if(a==null)return false;
        int next;
        switch(key){
            case Keys.Left:next=a.Current-1;break;
            case Keys.Right:next=a.Current+1;break;
            case Keys.Home:next=a.Low;break;
            case Keys.End:next=a.High;break;
            default:return false;
        }
        try{a.Commit(a.Clamp(next));}catch(Exception e){Problem(e);}
        Invalidate();return true;
    }
    private void EditNumber(string id,RangeValue range,string unit,int size=14){
        CancelNumberEdit();
        var spot=spots.Find(s=>s.id==id);
        if(spot==null||!spot.enabled)return;
        if(!content.Contains(spot.r)){
            FocusSpot(spot);Refresh();
            spot=spots.Find(s=>s.id==id);
            if(spot==null||!spot.enabled||!content.Contains(spot.r))return;
        }
        CancelHint();focusId=id;keyFocus=false;
        string label=T(range.Name),limits=range.Low+"–"+range.High+unit;
        var bounds=D(spot.r);
        var font=Face(size,true);
        while(font.Height>bounds.Height-4&&font.Size>8)
            font=FacePx((int)font.Size-1,ui.Weight(Role(size,true),true));
        var edit=new NumberInput{Id=id,Page=page,Range=range,Context=NumberContext(range),
            Text=range.Current.ToString(),TextAlign=HorizontalAlignment.Center,Font=font,MaxLength=16,
            Warning=label+" · "+limits,AccessibleName=label,AccessibleDescription=limits};
        var frame=new DesktopField(c,edit,capitals:true){Bounds=bounds};
        ClipCorners(frame,ui.ControlRadius(scale));
        numberInput=edit;
        ClientSizeChanged+=CloseOnResize;
        edit.TextChanged+=(s,e)=>{
            ClearNumberWarning(edit);
            edit.ForeColor=edit.TextLength==0||edit.TryValue(out _)?c.ink:RGB(c.light?0xb12b40:0xff9090);
        };
        edit.LostFocus+=(s,e)=>{
            if(numberInput==edit&&IsHandleCreated&&!closing)
                BeginInvoke(new Action(()=>{if(numberInput==edit&&!edit.Focused)CancelNumberEdit();}));
        };
        // A native single-line edit otherwise consumes the wheel before
        // the owner can scroll or retire the field at its old position.
        void Wheel(object sender,MouseEventArgs e){
            if(e is HandledMouseEventArgs handled)handled.Handled=true;
            if(numberInput==edit)OnMouseWheel(new MouseEventArgs(e.Button,e.Clicks,bounds.X,bounds.Y,e.Delta));
        }
        edit.MouseWheel+=Wheel;frame.MouseWheel+=Wheel;
        Controls.Add(frame);frame.BringToFront();
        edit.Focus();edit.SelectAll();
        Invalidate(bounds);
    }
    private void NumberField(string name,string key,int x,int y,int w,int lo,int hi,string unit="",bool slider=true,bool grouped=false){
        int margin=Inset(),label=Math.Max(120,Measure(T(name),15,true)+margin+14),end=x+w-margin;
        int bw=NumberWidth,sw=(w-label-bw-margin-28)&~1;
        bool stacked=slider&&sw<76;
        if(stacked){label=margin-4;sw=(w-label-bw-margin-28)&~1;}
        int value=Math.Max(lo,Math.Min(hi,Adjusted(key)));
        string id=slider?"number-"+key:key;
        var range=new RangeValue{Key=key,Low=lo,High=hi,Current=value,Name=name,Commit=n=>{if(outputDraft!=null&&outputDraft.ContainsKey(key))EditFormat(key,n);else Apply((key,n));}};
        if(!grouped)Box(R(x,y,w,56),10,c.card,c.line);
        Label(T(name),R(x+margin,y+(stacked?2:0),slider&&!stacked?label-margin:w-2*margin-9-bw,stacked?24:56),15,c.ink,true);
        if(slider){
            var hit=R(x+label,y+(stacked?25:8),sw+16,stacked?30:40);
            var track=R(hit.X+8,hit.Top+hit.Height/2-2,sw,4);
            range.Track=track;
            Register(key,hit,T(name)+" · "+value+unit,()=>EditNumber(id,range,unit));
            spots[spots.Count-1].range=range;
            int at=track.X+(int)Math.Round(sw*(value-(double)lo)/(hi-lo));
            Box(track,2,c.rangeTrack);Box(R(track.X,track.Y,at-track.X,4),2,c.rangeAccent);
            Box(R(at-7,track.Y-5,14,14),7,c.rangeAccent);
            Box(R(at-3,track.Y-1,6,6),3,c.paper);
        }
        var field=R(end-bw,y+28-InputHeight/2,bw,InputHeight);
#if PREVIEW_TEST
        ReviewNumber(key,field,value+unit);
#endif
        Button(id,field,T(name)+" · "+value+unit,()=>EditNumber(id,range,unit),c.field,c.line);
        Label(value+unit,field,14,c.ink,true,1);
    }
    private int ChoiceField(string name,string key,int x,int y,int w,string[] labels,int[] values=null){
        int chosen=values==null?Value(key):Array.IndexOf(values,Value(key));
        string title=chosen>=0&&chosen<labels.Length?T(labels[chosen]):Value(key).ToString();
        int h=RowHeight(53),mw=ChoiceWidth(w),margin=Inset();
        Button(key,R(x,y,w,h),T(name)+" · "+title,
            ()=>SelectValue(key,key,values??Enumerable.Range(0,labels.Length).ToArray(),labels),c.card,c.line);
        Label(T(name),R(x+margin,y,w-2*margin-mw-10,h),15,c.ink,true);
        ChoiceField(key,x+w-margin,y+h/2,mw,title);
        return h+RowSpace();
    }
    private int Category(int x,int y,int w,string title){
        y+=Tuned?ui.Int("group")-23:0;
        Label(T(title),R(x,y+13,w,35),16,c.ink,true);
        return y+55;
    }
 }
}
