using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private static readonly string[] toolLabels={
        "Прямоугольная область","Овальная область","Произвольная область","Выбор объекта","Рамка","Эллипс","Линия",
        "Стрелка","Перо","Текст","Выноска","Номер","Изображение","Штамп","Эмодзи","Указатель мыши","Маркер",
        "Умный ластик","Размытие","Мозаика","Лупа","Подсветка"
    };
    private int[] editorOrder;
    private int editorFlags;
    private bool barPending;
    private static int[] StandardTools(bool basic)=>Enumerable.Range(1,22)
        .Select(k=>!basic||k==1||k>=4&&k<=10||k==18||k==20?k:-k).ToArray();
    private static bool ToolOrderOk(int[] ids){
        if(ids==null||ids.Length!=22||ids.Any(i=>i==0||i< -22||i>22))return false;
        return ids.Any(i=>i>=1&&i<=3)&&ids.Select(i=>Math.Abs(i)).Distinct().Count()==22;
    }
    private void RequestTools(int command=0,int parameter=0,int[] values=null){
        if(barPending||!ready||closing)return;
        if(command==1&&!ToolOrderOk(values))throw new InvalidDataException();
        if(!Program.Send(Op.Bar,command,parameter,text:values==null?"":string.Join(",",values)))throw new IOException();
        barPending=true;
    }
    private void ToolsResult(int flags,int result,string text){
        barPending=false;
        if(!ready||closing)return;
        var list=(text??"").Split(',');
        var order=new int[list.Length];
        for(int i=0;i<list.Length;i++)if(!int.TryParse(list[i],out order[i]))throw new InvalidDataException();
        if(!ToolOrderOk(order))throw new InvalidDataException();
        editorOrder=order;editorFlags=flags;
        if(result<0)Warn(T("Не удалось сохранить панель."));
        else if(result>0&&page=="region")Notice(T("Сохранено"));
        Invalidate();if(page=="region")RestoreSearchFocus();
    }
    private void EditTools(){
        if(editorOrder==null||barPending){RequestTools();return;}
        using(var d=new ToolsDialog(this,editorOrder,editorFlags))
            if(d.ShowDialog(this)==DialogResult.OK)RequestTools(1,d.Contrast?1:0,d.Result);
    }
    private int MarkupControls(int x,int y,int w){
        string summary=editorOrder==null?"…":editorOrder.Count(n=>n>0)+" / 22";
        y+=SettingLine("markup-order","Инструменты разметки",summary,x,y,w,EditTools,"tool-freehand");
        bool on=(editorFlags&2)!=0;
        var r=R(x,y,w,53);
        Button("markup-guides",r,T("Умные направляющие"),()=>RequestTools(2,on?0:1),c.card,c.line,!barPending&&editorOrder!=null);
        Label(T("Умные направляющие"),R(x+18,y,w-96,53),15,c.ink,true);Switch(r.Right-54,y+26,on);return y+59;
    }
 }
}
