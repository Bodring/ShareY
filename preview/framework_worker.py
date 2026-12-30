"""Stage the optional .NET Framework capture worker, leaving Classic intact.

The shell already uses .NET Framework 4.8. Do not ship a second CLR with this
variant. Resolve only pinned runtime assemblies from signed NuGet packages,
the local NuGet cache or byte-identical SDK copies. Builds are offline.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parent / "framework"
LIBS = json.loads((ROOT / "dependencies.json").read_text("utf-8"))
# This is a runtime input, not an assembly reference for Roslyn.
NATIVE_SKIA = {
    "id": "SkiaSharp.NativeAssets.Win32",
    "version": "3.119.4",
    "archive": "5a5698b1b4e1fdc9ffe9868df6874db5fa69f21a4de76ba71a01a542e9b43391",
    "path": "runtimes/win-x64/native/libSkiaSharp.dll",
    "sha256": "7dec3ba900ab353491e6446f0083739924c6f8dd668832e2f09d38ebffdbbe1c",
}
FRAMEWORK = ("mscorlib System System.Core System.Windows.Forms System.Drawing Accessibility "
             "System.IO.Compression System.IO.Compression.FileSystem System.Xml System.Xml.Linq "
             "System.Security System.Net.Http System.Numerics System.Runtime.Serialization Microsoft.CSharp").split()
ENGINE = {"LiteCapture.exe", "LiteCapture.exe.config", "ffmpeg.exe", "GalleryWorker.exe",
          "ScreenCapture.dll", "ShareY.Pdf.dll", "MarkProject.dll", "MarkPaint.dll",
          "ImageExport.dll", "libSkiaSharp.dll", "Sunrise.jpg", "icon-roles.txt",
          "Classic.syi", "HackerNoon.syi", "Mono.syi", "Optics.syi", "Pixelarticons.syi", "Retro16.syi",
          "sounds/CaptureSound.wav", "sounds/ActionCompletedSound.wav"}
ENGINE.update(Path(d["path"]).name for d in LIBS)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def archive_digest(stream, copy=None):
    h = hashlib.sha256()
    length = 0
    for block in iter(lambda: stream.read(256 * 1024), b""):
        length += len(block)
        if length > 96 * 1024 * 1024:
            raise ValueError("NuGet archive exceeds the size limit")
        h.update(block)
        if copy is not None:
            copy.write(block)
    return h.hexdigest()


def package(d):
    name, version = d["id"].lower(), d["version"]
    return f"{name}.{version}.nupkg"


def resolve(d, packages=None):
    name = d["id"].lower()
    filename = Path(d["path"]).name
    cache = Path(os.environ.get("NUGET_PACKAGES", Path.home() / ".nuget/packages")) / name / d["version"]
    archives = ([packages / package(d)] if packages else []) + [cache / package(d)]
    for archive in archives:
        if archive.is_file():
            with archive.open("rb") as stream:
                if archive_digest(stream) != d["archive"]:
                    raise ValueError(f"Unexpected NuGet package: {archive}")
                stream.seek(0)
                with zipfile.ZipFile(stream) as z:
                    data = z.read(d["path"])
            if digest(data) != d["sha256"]:
                raise ValueError(f"Unexpected assembly in {archive}")
            return data
    sdk = Path(os.environ["ProgramFiles"]) / "dotnet/sdk"
    for path in [cache / d["path"], *sorted(sdk.glob(f"*/Sdks/Microsoft.NET.Sdk/tools/net472/{filename}"))]:
        if path.is_file():
            data = path.read_bytes()
            if digest(data) == d["sha256"]:
                return data
    raise FileNotFoundError(f"Missing {package(d)}. See framework/README.md")


def verify(run):
    folder = run / "engine"
    for rec in LIBS:
        path = folder / Path(rec["path"]).name
        if digest(path.read_bytes()) != rec["sha256"]:
            raise ValueError(f"Unpinned worker dependency: {path}")
    if digest((folder / "libSkiaSharp.dll").read_bytes()) != NATIVE_SKIA["sha256"]:
        raise ValueError("Wrong native SkiaSharp build")
    for item, target in (("LiteCapture.exe.config", "engine/LiteCapture.exe.config"),
                         ("library-license.txt", "licenses/worker-MIT.txt"),
                         ("dotnet-notices.txt", "licenses/dotnet-notices.txt")):
        if (run / target).read_bytes() != (ROOT / item).read_bytes():
            raise ValueError(f"Missing or stale {target}")
    if any((folder / name).exists() for name in ("LiteCapture.dll", "LiteCapture.runtimeconfig.json",
                                                  "coreclr.dll", "System.Private.CoreLib.dll", "WinRT.Runtime.dll")):
        raise ValueError("Mixed worker runtimes")


def restore(folder):
    # Download data only on explicit request. Never extract arbitrary archive paths.
    from urllib.request import urlopen
    folder.mkdir(parents=True, exist_ok=True)
    for d in (*LIBS, NATIVE_SKIA):
        target = folder / package(d)
        if not target.exists():
            url = f"https://api.nuget.org/v3-flatcontainer/{d['id'].lower()}/{d['version']}/{target.name}"
            with tempfile.TemporaryFile(dir=folder) as temp:
                with urlopen(url, timeout=60) as stream:
                    if archive_digest(stream, temp) != d["archive"]:
                        raise ValueError(f"NuGet digest mismatch: {target.name}")
                temp.seek(0)
                with target.open("xb") as output:
                    shutil.copyfileobj(temp, output)
        resolve(d, folder)
        print("OK", target.name)


def compile_script(src):
    # Reuse the canonical list of sources, test flags, icons and resources.
    path = src / "compile-engine.ps1"
    lines = path.read_text("utf-8-sig").splitlines()
    references, = [s for s in lines if s.startswith("$refs=")]
    command, = [s for s in lines if s.startswith("dotnet $compiler.FullName ")]
    if command.count("@refs ") != 1 or command.count("LiteCapture.dll") != 1:
        raise ValueError("Unknown worker compilation command")
    fx = ",".join(repr(s) for s in FRAMEWORK)
    local = ",".join(repr(d["id"]) for d in LIBS)
    lines[lines.index(references)] = (
        '$fx=Join-Path $env:WINDIR "Microsoft.NET/Framework64/v4.0.30319"\n'
        f'$refs=@(@({fx})|ForEach-Object {{"/r:$fx\\$_.dll"}})\n'
        f'$refs+=@(@({local})|ForEach-Object {{"/r:$dir\\$_.dll"}})')
    lines[lines.index(command)] = (command.replace("LiteCapture.dll", "LiteCapture.exe")
        .replace("@refs ", r'/platform:x64 "/win32manifest:$PSScriptRoot\worker.manifest" @refs "$PSScriptRoot\FrameworkCompat.cs" "$PSScriptRoot\BinaryPipe.cs" '))
    path.write_text("\n".join(lines) + "\n", "utf-8-sig")


def stage(src, packages):
    run = src.parent
    engine = run / "engine"
    native = engine / "libSkiaSharp.dll"
    if native.is_symlink():
        raise ValueError(f"Unexpected linked worker library {native}")
    # Older local trees may already include the DLL. verify() checks its pin.
    for lib in (LIBS if native.exists() else [*LIBS, NATIVE_SKIA]):
        file = engine / Path(lib["path"]).name
        data = resolve(lib, packages)
        if file.is_symlink() or file.resolve().parent != engine.resolve():
            raise ValueError(f"Unexpected linked worker assembly {file}")
        if not file.exists() or file.read_bytes() != data:
            file.write_bytes(data)
    shutil.copyfile(ROOT / "FrameworkCompat.cs", src / "FrameworkCompat.cs")
    shutil.copyfile(ROOT.parent / "BinaryPipe.cs", src / "BinaryPipe.cs")
    shutil.copyfile(ROOT / "worker.manifest", src / "worker.manifest")
    shutil.copyfile(ROOT / "LiteCapture.exe.config", engine / "LiteCapture.exe.config")
    shutil.copyfile(ROOT / "dotnet-notices.txt", run / "licenses/dotnet-notices.txt")
    shutil.copyfile(ROOT / "library-license.txt", run / "licenses/worker-MIT.txt")
    verify(run)
    compile_script(src)
    (src / "capture-libraries.txt").write_text(
        "".join(Path(d["path"]).name + "\n" for d in LIBS) + "libSkiaSharp.dll\n", "utf-8")

    def change(file, before, after, count=1):
        path = src / file
        code = path.read_text("utf-8-sig")
        if code.count(before) != count:
            raise ValueError(f"Unexpected {file} API use: {before[:72]}")
        path.write_text(code.replace(before, after), "utf-8-sig")

    # This variant compiles the worker directly, without a prebuilt apphost.
    change("build.ps1", "'LiteCapture.exe','ffmpeg.exe'", "'ffmpeg.exe'")
    for file, count in (("LiteCapture", 1), ("IconCompiler", 4), ("WorkerDialogs", 3), ("PdfSource", 2)):
        change(file + ".cs", "Math.Clamp(", "Fx48.Clamp(", count)
    for file in ("LiteCapture", "BrowserSetup", "MovieTools", "RenderSource", "Upload"):
        change(file + ".cs", "Path.IsPathFullyQualified(", "Fx48.Absolute(", 2 if file == "Upload" else 1)
    for file in ("BrowserSetup", "Export", "IconCompiler", "Upload"):
        change(file + ".cs", "File.Move(tmp,", "Fx48.Publish(tmp,")
    for file in ("LiteCapture", "CaptureSession"):
        change(file + ".cs", "Environment.ProcessId", "Fx48.GetCurrentProcessId()")
    for file in ("LiteCapture", "RenderSource"):
        change(file + ".cs", "Environment.TickCount64", "Fx48.Ticks", 2)
    change("CaptureSession.cs", " || GC.GetGCMemoryInfo().TotalCommittedBytes>12*1024*1024", "")
    change("CaptureSession.cs", "GCCollectionMode.Aggressive", "GCCollectionMode.Forced")
    change("MovieTools.cs", "var options=new EnumerationOptions{IgnoreInaccessible=true,AttributesToSkip=FileAttributes.ReparsePoint|FileAttributes.Offline};", "")
    for parent, mask in (("root", "????-??"), ("month", ".ShareY-*")):
        change("MovieTools.cs", f'Directory.EnumerateDirectories({parent},"{mask}",options)', f'Fx48.Folders({parent},"{mask}")')
    change("MovieTools.cs", "Application.SetHighDpiMode(HighDpiMode.PerMonitorV2);", "// Set by LiteCapture.exe.config.")
    change("PdfSource.cs", "File.OpenHandle(filename,", "new FileStream(filename,")
    change("PdfSource.cs", "pdfOpen(file,out", "pdfOpen(file.SafeFileHandle,out")
    change("IconCompiler.cs", "float.IsFinite(", "Fx48.Finite(")
    change("IconCompiler.cs", "char.IsAsciiLetterOrDigit(", "Fx48.AsciiToken(")
    change("IconCompiler.cs", "transforms.Split(')',StringSplitOptions", "transforms.Split(new[]{')'},StringSplitOptions")
    change("IconCompiler.cs", 'stream.Write("SYI1"u8)', 'stream.Write("SYI1"u8.ToArray())')
    change("Export.cs", "System.Diagnostics.Stopwatch.GetElapsedTime(start)", "Fx48.Elapsed(start)")
    change("Export.cs", """            Span<char> token=stackalloc char[length];
            for(int i=0;i<length;i++)token[i]=alphabet[RandomNumberGenerator.GetInt32(alphabet.Length)];
            parts.Add(new string(token));""", "            parts.Add(Fx48.Token(alphabet,length));")
    change("RenderSource.cs", "NativeMemory.Alloc((nuint)size)", "Marshal.AllocHGlobal(size)")
    change("RenderSource.cs", "NativeMemory.Free(bytes)", "Marshal.FreeHGlobal((IntPtr)bytes)")
    change("RenderSource.cs", "StandardInputEncoding=new UTF8Encoding(false)", "")
    change("RenderSource.cs", "if(!editor.Start())", "BinaryPipe.Prepare();if(!editor.Start())")
    change("UploadUI.cs", "Path.TrimEndingDirectorySeparator(", "Fx48.TrimSeparator(")
    for ch in (r"\\", r"\r", r"\n", ":"):
        change("Upload.cs", f".Contains('{ch}')", f".IndexOf('{ch}')>=0")
    change("Upload.cs", "ex is HttpRequestException he&&he.StatusCode.HasValue?(int)he.StatusCode.Value:", "ex is Fx48.HttpFailure he?he.Code:")
    change("Upload.cs", "response.EnsureSuccessStatusCode();", "Fx48.CheckStatus(response);")
    change("Upload.cs", "response.Content.Headers.ContentType?.MediaType", "response.Content?.Headers?.ContentType?.MediaType")
    change("Upload.cs", "Environment.ProcessPath", "Fx48.ExePath")
    change("Upload.cs", "SHA256.HashData(", "Fx48.Hash(", 3)
    change("Upload.cs", "Convert.ToHexString(", "Fx48.Hex(")
    change("Upload.cs", "remote.EndsWith(':')", 'remote.EndsWith(":",StringComparison.Ordinal)')
    change("Upload.cs", 'foreach(string arg in new[]{"rcat"', 'start.Arguments=Fx48.Arguments(new[]{"rcat"')
    change("Upload.cs", '"--retries","1"})', '"--retries","1"});')
    change("Upload.cs", "start.ArgumentList.Add(arg);", "BinaryPipe.Prepare();")
    change("Upload.cs", "await child.WaitForExitAsync(timeout.Token);", "await child.Wait(timeout.Token);")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--restore", type=Path, required=True, help="Directory for the pinned official .nupkg files")
    restore(parser.parse_args().restore)
