using System;
using System.Runtime.InteropServices;
using System.Windows.Forms;
using Accessibility;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // Keep one STA automation object per live custom control. The Framework
    // bridge makes a new COM wrapper for each accChild request, including
    // repeated queries for the same item. Native inputs keep their own provider.
    [DllImport("oleacc.dll", ExactSpelling=true)]
    private static extern IntPtr LresultFromObject(ref Guid type,IntPtr flags,[MarshalAs(UnmanagedType.Interface)] IAccessible instance);
    [DllImport("oleacc.dll", ExactSpelling=true)]
    private static extern int AccessibleObjectFromWindow(IntPtr window,uint what,ref Guid type,[MarshalAs(UnmanagedType.Interface)] out IAccessible result);

    private bool AnswerClient(ref Message message){
        if(!ready||closing||unchecked((int)message.LParam.ToInt64())!=-4)return false; // OBJID_CLIENT
#if PREVIEW_TEST
        if(Program.Quiet&&Environment.GetEnvironmentVariable("SHAREY_QA_FRAMEWORK_MSAA")=="1")return false;
#endif
        try{
            var id=typeof(IAccessible).GUID;
            var root=(SurfaceAccessible)AccessibilityObject;
            var result=LresultFromObject(ref id,message.WParam,root.Export);
            if(result==IntPtr.Zero)return false;
            message.Result=result;return true;
        }catch(COMException){return false;}
    }

    internal static object SystemObject(IntPtr hwnd,uint kind){
        var type=typeof(IAccessible).GUID;
        return AccessibleObjectFromWindow(hwnd,kind,ref type,out var result)==0?result:null;
    }
    internal object ExportAccessible(object value){
        if(value is SurfaceAccessible root)return root.Export;
        if(value is ActionAccessible control)return control.Export;
        if(value is int||value is string||value==null)return value;
        var input=search;
        if(input!=null&&input.IsHandleCreated&&ReferenceEquals(value,input.AccessibilityObject))
            return SystemObject(input.Handle,0xfffffffc);
        return Marshal.IsComObject(value)?value:null;
    }
 }

 [ComVisible(true), Guid("00000114-0000-0000-C000-000000000046"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
 public interface IOleWindow {
     [PreserveSig]int GetWindow(out IntPtr handle);
     [PreserveSig]int ContextSensitiveHelp(int enter);
 }

 [ComVisible(true),ClassInterface(ClassInterfaceType.None),ComDefaultInterface(typeof(IAccessible))]
 public sealed class AccessiblePeer : StandardOleMarshalObject, IAccessible, IOleWindow {
     private readonly Shell host;
     private readonly IAccessible source;
     private readonly bool isRoot;
     private object Export(object value)=>host.ExportAccessible(value);
     internal AccessiblePeer(Shell window,AccessibleObject control){
         host=window;source=(IAccessible)control;isRoot=ReferenceEquals(window.AccessibilityObject,control);
     }
     int IOleWindow.GetWindow(out IntPtr handle){
         handle=host.IsHandleCreated?host.Handle:IntPtr.Zero;
         return handle==IntPtr.Zero?unchecked((int)0x80004005):0;
     }
     int IOleWindow.ContextSensitiveHelp(int enter)=>unchecked((int)0x80004001);
     object IAccessible.accParent=>isRoot?
         (host.IsHandleCreated?Shell.SystemObject(host.Handle,0):null):Export(source.accParent);
     int IAccessible.accChildCount=>source.accChildCount;
     object IAccessible.get_accChild(object child)=>Export(source.get_accChild(child));
     string IAccessible.get_accName(object child)=>source.get_accName(child);
     string IAccessible.get_accValue(object child)=>source.get_accValue(child);
     string IAccessible.get_accDescription(object child)=>source.get_accDescription(child);
     object IAccessible.get_accRole(object child)=>source.get_accRole(child);
     object IAccessible.get_accState(object child)=>source.get_accState(child);
     string IAccessible.get_accHelp(object child)=>source.get_accHelp(child);
     int IAccessible.get_accHelpTopic(out string path,object child)=>source.get_accHelpTopic(out path,child);
     string IAccessible.get_accKeyboardShortcut(object child)=>source.get_accKeyboardShortcut(child);
     object IAccessible.accFocus=>Export(source.accFocus);
     object IAccessible.accSelection=>Export(source.accSelection);
     string IAccessible.get_accDefaultAction(object child)=>source.get_accDefaultAction(child);
     void IAccessible.accSelect(int flags,object child)=>source.accSelect(flags,child);
     void IAccessible.accLocation(out int x,out int y,out int w,out int h,object child)=>source.accLocation(out x,out y,out w,out h,child);
     object IAccessible.accNavigate(int direction,object start)=>Export(source.accNavigate(direction,start));
     object IAccessible.accHitTest(int x,int y)=>Export(source.accHitTest(x,y));
     void IAccessible.accDoDefaultAction(object child)=>source.accDoDefaultAction(child);
     void IAccessible.set_accName(object child,string name)=>throw new NotSupportedException();
     void IAccessible.set_accValue(object child,string value)=>throw new NotSupportedException();
 }
}
