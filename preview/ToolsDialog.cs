using System;
using System.IO;
using System.Linq;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private sealed class ToolsDialog : OrderEditor {
        private static readonly string[] roles={
            "region-rectangle","region-ellipse","region-freehand","select","rectangle","ellipse","line","arrow","freehand",
            "text","speech-balloon","step","image","clone","emoji","cursor","highlight","smart-eraser","blur","pixelate","magnify","spotlight"};
        private readonly bool highContrast;
        private int[] order;
        internal bool Contrast=>Option;
        internal int[] Result=>order.ToArray();
        protected override bool CanApply=>ToolOrderOk(order);
        protected override string Hint=>highContrast?L("В Windows включён высокий контраст.")+" "+base.Hint:base.Hint;
        internal ToolsDialog(Shell owner,int[] initial,int flags):base(owner,"Инструменты разметки",true){
            highContrast=(flags&4)!=0;
            LoadTools(initial,0,false,(flags&1)!=0);
        }
        private string CategoryOf(int id){
            if(id<=4)return L("Выбор");
            if(id<=9)return L("Фигуры и линии");
            if(id<=12)return L("Текст и номера");
            if(id<=16)return L("Изображения");
            return L("Эффекты");
        }
        protected override Item[] ReadRows()=>order.Select(n=>{
            int id=Math.Abs(n);
            return new Item(L(toolLabels[id-1]),"tool-"+roles[id-1],n>0,false,CategoryOf(id));
        }).ToArray();
        private void SaveStep(int index){
            var snapshot=Result;bool contrast=Contrast;
            Remember(()=>LoadTools(snapshot,index,false,contrast));
        }
        protected override void ChangeOption(bool on){
            SaveStep(Selected);UpdateRows(Selected,on);
        }
        private int[] WithVisibility(bool all){
            // The sign encodes visibility. Resolve by tool ID so only Reset
            // changes a manually arranged sequence back to the default.
            var preset=StandardTools(!all);
            return order.Select(n=>preset[Math.Abs(n)-1]).ToArray();
        }
        protected override void Choose(bool all)=>LoadTools(WithVisibility(all),Selected);
        protected override void RestoreDefault()=>LoadTools(StandardTools(false),0);
        protected override void Toggle(int index,bool on)=>Change(index,on);
        internal bool Change(int index,bool on){
            int id=Math.Abs(order[index]);
            if(!on&&id<=3&&order[index]>0&&order.Count(n=>n>0&&n<=3)==1){
                WarnRow("Оставьте один способ выделения.");return false;
            }
            if((order[index]>0)==on)return true;
            SaveStep(index);order[index]=on?id:-id;
            Status(index,Contrast);return true;
        }
        private void Status(int index,bool contrast){
            string type=order.All(n=>n>0)?"Все инструменты":order.SequenceEqual(WithVisibility(false))?"Только основные":"Своя";
            Text=L("Инструменты разметки")+"   ·   "+order.Count(n=>n>0)+" / "+order.Length;
            AccessibleDescription=L(type);
            UpdateRows(index,contrast);
        }
        internal void LoadTools(int[] values,int selected,bool remember=true,bool? contrast=null){
            if(!ToolOrderOk(values))throw new InvalidDataException();
            if(remember&&order!=null&&!values.SequenceEqual(order))SaveStep(Selected);
            order=values.ToArray();Status(selected,contrast??Contrast);
        }
        protected override void Reorder(int a,int b){
            if(a<0||a>=order.Length||b<0||b>=order.Length||a==b)return;
            var next=order.ToList();int item=next[a];next.RemoveAt(a);next.Insert(b,item);
            SaveStep(a);LoadTools(next.ToArray(),b,false);
        }
        internal void MoveTool(int delta)=>Reorder(Selected,Selected+delta);
    }
 }
}
