using System.Drawing;
using System.Windows.Forms;

internal static class Tool {
    internal static void Build(Form window) {
        window.Controls.Add(new Label {
            Text=window.Text, Dock=DockStyle.Fill,
            TextAlign=ContentAlignment.MiddleCenter, ForeColor=ToolHost.Ink
        });
    }
}
