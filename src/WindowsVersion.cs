using System.Reflection;

[assembly: AssemblyVersion(WindowsVersion.Build)]
[assembly: AssemblyFileVersion(WindowsVersion.Build)]
[assembly: AssemblyInformationalVersion(WindowsVersion.Product)]

internal static class WindowsVersion {
    internal const string Build = "0.9.0.2";
    internal const string Product = "0.9.0";
    internal const string Label = Product;
}
