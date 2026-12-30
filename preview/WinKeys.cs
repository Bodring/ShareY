using System;
using System.Text;
using System.Runtime.InteropServices;
namespace ShareYPreview {
 internal sealed partial class Shell {
    [DllImport("user32.dll",CharSet=CharSet.Unicode)]private static extern uint MapVirtualKeyW(uint code,uint type);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)]private static extern int GetKeyNameTextW(int bits,StringBuilder text,int length);
 }
}
