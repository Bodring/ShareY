using System;
using System.Drawing;
using System.Windows.Forms;

internal static class Tool {
    // Count Unicode code points excluding line breaks. A word is a run of non-whitespace.
    internal static int[] Count(string s) {
        int letters=0,words=0,lines=s.Length==0?0:1,compact=0;
        bool inWord=false;
        for(int i=0;i<s.Length;i++) {
            char ch=s[i];
            if(ch=='\r' || ch=='\n') {
                if(ch=='\r' && i+1<s.Length && s[i+1]=='\n')i++;
                inWord=false;
                lines++;
                continue;
            }
            letters++;
            if(char.IsWhiteSpace(ch))inWord=false;
            else {
                if(!inWord)words++;
                inWord=true;
                compact++;
            }
            if(char.IsSurrogatePair(s,i))i++;
        }
        return new[]{letters,compact,words,lines};
    }

    internal static void Build(Form window) {
        string[] labels={
            ToolHost.Pick("Знаков","Characters","Zeichen","Caracteres","Caractères","字符"),
            ToolHost.Pick("Без пробелов","No spaces","Ohne Leerraum","Sin espacios","Sans espaces","不含空格"),
            ToolHost.Pick("Слов","Words","Wörter","Palabras","Mots","单词"),
            ToolHost.Pick("Строк","Lines","Zeilen","Líneas","Lignes","行")
        };
        string prompt=ToolHost.Pick("Введите или вставьте текст","Type or paste text","Text eingeben oder einfügen",
            "Escribe o pega texto","Écrivez ou collez du texte","输入或粘贴文本");
        var heading=new Label{Text=prompt, AutoEllipsis=true, Dock=DockStyle.Fill,
            TextAlign=ContentAlignment.MiddleLeft, Font=new Font(window.Font,FontStyle.Bold)};
        var clear=new Button{Text=ToolHost.Pick("Очистить","Clear","Leeren","Borrar","Effacer","清空"),
            AutoSize=true, Dock=DockStyle.Right,FlatStyle=FlatStyle.Flat, ForeColor=ToolHost.Ink,BackColor=ToolHost.Surface};
        clear.FlatAppearance.BorderSize=0;
        var header=new Panel{Dock=DockStyle.Top,Height=(int)(37*ToolHost.Zoom)};
        header.Controls.Add(heading);
        header.Controls.Add(clear);
        var input=new TextBox{Dock=DockStyle.Fill, Multiline=true, MaxLength=1000000, AcceptsReturn=true,
            AccessibleName=prompt,ScrollBars=ScrollBars.Vertical, BorderStyle=BorderStyle.None,BackColor=ToolHost.Surface,ForeColor=ToolHost.Ink};
        var card=new Panel{Dock=DockStyle.Fill, BackColor=ToolHost.Surface,Padding=new Padding((int)(12*ToolHost.Zoom))};
        card.Controls.Add(input);
        var frame=new Panel{Dock=DockStyle.Fill,Padding=new Padding(0,(int)(13*ToolHost.Zoom),0,0)};
        frame.Controls.Add(card);
        var totals=new TableLayoutPanel{Dock=DockStyle.Bottom,Height=(int)(87*ToolHost.Zoom),ColumnCount=4,RowCount=2};
        totals.RowStyles.Add(new RowStyle(SizeType.Percent,59));
        totals.RowStyles.Add(new RowStyle(SizeType.Percent,41));
        var values=new Label[4];
        for(int i=0;i<4;i++) {
            totals.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,25));
            values[i]=new Label{Dock=DockStyle.Fill,TextAlign=ContentAlignment.BottomCenter,AutoEllipsis=true,
                Font=new Font("Segoe UI",16*ToolHost.Zoom,FontStyle.Bold),ForeColor=ToolHost.Ink};
            var title=new Label{Text=labels[i],Dock=DockStyle.Fill,TextAlign=ContentAlignment.TopCenter,
                ForeColor=ToolHost.Secondary, Font=new Font("Segoe UI",9*ToolHost.Zoom),AutoEllipsis=true};
            totals.Controls.Add(values[i],i,0);
            totals.Controls.Add(title,i,1);
        }
        Action refresh=delegate {
            var counts=Count(input.Text);
            for(int i=0;i<4;i++){
                values[i].Text=counts[i].ToString();
                values[i].AccessibleName=labels[i]+" "+values[i].Text;
            }
            clear.Visible=input.TextLength>0;
        };
        input.TextChanged+=delegate{refresh();};
        clear.Click+=delegate{input.Clear();input.Focus();};
        card.Paint+=delegate(object sender,PaintEventArgs e) {
            using(var pen=new Pen(ToolHost.Accent,2))e.Graphics.DrawLine(pen,0,0,card.Width,0);
        };
        window.Controls.Add(frame);
        window.Controls.Add(totals);
        window.Controls.Add(header);
        window.Shown+=delegate{input.Focus();};
        refresh();
    }
}
