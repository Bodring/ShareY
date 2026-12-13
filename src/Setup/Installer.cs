using System;
using System.IO;
using System.IO.Compression;
using System.Text;
using System.Text.RegularExpressions;
using System.Linq;
using System.Collections.Generic;
using System.Security.Cryptography;
using System.Threading;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Runtime.InteropServices.ComTypes;

[assembly: AssemblyTitle("Установка ShareY")]
[assembly: AssemblyProduct("ShareY")]
[assembly: AssemblyVersion("0.5.16.0")]
[assembly: AssemblyFileVersion("0.5.16.0")]

namespace ShareYSetup {
    // Keep the original bytes, encoding, line endings, comments and other sections.
    internal sealed class Profile {
        internal readonly string Target, Source, Folder;
        internal readonly bool Legacy;
        readonly byte[] original, prefix;
        readonly Encoding encoding;
        readonly string text;
        readonly int start, length;
        readonly string insert;

        static byte[] Read(string path) {
            var info = new FileInfo(path);
            if (info.Length > 4*1024*1024 || (info.Attributes & (FileAttributes.ReparsePoint|FileAttributes.Offline)) != 0)
                throw new IOException("Невозможно безопасно прочитать файл настроек.");
            return File.ReadAllBytes(path);
        }
        internal Profile(string local, string pictures) {
            string root = Path.Combine(local, "ShareY");
            Target = Path.Combine(root,"settings.ini");
            Source = Target;
            string old = Path.Combine(local,"ShareX-Lite");
            if (!Directory.Exists(root) && Directory.Exists(old) &&
                (File.GetAttributes(old)&FileAttributes.ReparsePoint)==0 && File.Exists(Path.Combine(old,"settings.ini"))) {
                Source = Path.Combine(old,"settings.ini");
                Legacy = true;
            }
            if (Directory.Exists(root) && (File.GetAttributes(root)&FileAttributes.ReparsePoint)!=0)
                throw new IOException("Папка настроек ShareY перенаправлена. Установка прервана.");
            if (File.Exists(Source)) original = Read(Source);
            byte[] bytes = original ?? new byte[0];
            if (original==null || bytes.Length==0 || (bytes.Length>=2 && bytes[0]==255 && bytes[1]==254))
                encoding = new UnicodeEncoding(false,true,true);
            else if (bytes.Length>=3 && bytes[0]==239 && bytes[1]==187 && bytes[2]==191)
                encoding = new UTF8Encoding(true,true);
            else encoding = Encoding.GetEncoding(Encoding.Default.CodePage, EncoderFallback.ExceptionFallback, DecoderFallback.ExceptionFallback);
            prefix = bytes.Length>0 && encoding.CodePage==Encoding.Default.CodePage &&
                !bytes.Take(encoding.GetPreamble().Length).SequenceEqual(encoding.GetPreamble()) ? new byte[0] : encoding.GetPreamble();
            text = bytes.Length==0 ? "" : encoding.GetString(bytes,prefix.Length,bytes.Length-prefix.Length);
            if (text.IndexOf('\0')>=0) throw new InvalidDataException("Не удалось прочитать кодировку настроек ShareY.");
            string nl = text.Contains("\r\n") ? "\r\n" : text.Contains("\n") ? "\n" : "\r\n";
            Folder = Path.Combine(pictures,"Screenshots");
            int section = -1, field = -1;
            bool lite = false;
            foreach (Match line in Regex.Matches(text,@"[^\r\n]+")) {
                string s = line.Value.Trim();
                if (s.StartsWith("[",StringComparison.Ordinal)) {
                    lite = s.Equals("[Lite]",StringComparison.OrdinalIgnoreCase);
                    if (lite) {
                        if (section>=0) throw new InvalidDataException("В файле настроек несколько разделов [Lite].");
                        section = line.Index+line.Length;
                    }
                    continue;
                }
                int equal = line.Value.IndexOf('=');
                if (!lite || equal<0 || !line.Value.Substring(0,equal).Trim().Equals("Folder",StringComparison.OrdinalIgnoreCase)) continue;
                if (field>=0) throw new InvalidDataException("В файле настроек несколько параметров Folder.");
                string rhs = line.Value.Substring(equal+1), value = rhs.Trim();
                field = line.Index + equal + 1 + rhs.Length - rhs.TrimStart().Length;
                if (value.Length>=2 && value[0]=='"' && value[value.Length-1]=='"') {
                    field++;
                    value = value.Substring(1,value.Length-2);
                }
                length = value.Length;
                if (value.Length>0) Folder = value;
            }
            if (field>=0) {start=field;insert="";}
            else if (section>=0) {start=section;insert=nl+"Folder=";}
            else {start=text.Length;insert=(text.Length>0 && !text.EndsWith("\n",StringComparison.Ordinal)?nl:"")+"[Lite]"+nl+"Folder=";}
        }
        internal void CheckUnchanged() {
            if ((original==null ? File.Exists(Source) : (!File.Exists(Source)||!Read(Source).SequenceEqual(original))) ||
                (Legacy && File.Exists(Target)))
                throw new IOException("Настройки изменились. Закройте установщик и откройте его снова.");
        }
        internal string Save(string folder) {
            CheckUnchanged();
            bool same = String.Equals(Folder.TrimEnd('\\'),folder.TrimEnd('\\'),StringComparison.OrdinalIgnoreCase);
            if (same && original!=null && !Legacy) return null;
            byte[] content;
            if (same && Legacy) content=original;
            else {
                string next = text.Remove(start,length).Insert(start,insert+folder);
                if (start==text.Length && insert.Length>0) next+="\r\n";
                content = prefix.Concat(encoding.GetBytes(next)).ToArray();
            }
            string dir = Path.GetDirectoryName(Target);
            Directory.CreateDirectory(dir);
            if ((File.GetAttributes(dir)&FileAttributes.ReparsePoint)!=0) throw new IOException("Небезопасная папка настроек.");
            string token=Guid.NewGuid().ToString("N");
            string temp=Path.Combine(dir,"settings-"+token+".tmp");
            using (var stream=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)) {
                stream.Write(content,0,content.Length);stream.Flush(true);
            }
            CheckUnchanged();
            if (Legacy) {
                foreach (string name in new[]{"editor.json","tools.ini"}) {
                    var source=new FileInfo(Path.Combine(Path.GetDirectoryName(Source),name));
                    string copy=Path.Combine(dir,name);
                    if (source.Exists && !File.Exists(copy) && source.Length<=4*1024*1024 &&
                        (source.Attributes&(FileAttributes.ReparsePoint|FileAttributes.Offline))==0)
                        source.CopyTo(copy,false);
                }
            }
            if (original==null || Legacy) {File.Move(temp,Target);return null;}
            string backup=Path.Combine(dir,"settings-before-0.5.16-"+DateTime.Now.ToString("yyyyMMdd-HHmmss")+"-"+token.Substring(0,8)+".bak");
            File.Copy(Target,backup,false);
            CheckUnchanged();
            File.Replace(temp,Target,null);
            return backup;
        }
    }

    internal static class Installer {
        internal const string Version="0.5.16";
        // WOF stores compressed data in the file itself. Only apply this to
        // fresh engine binaries, using the exclusive handle we just wrote.
        [StructLayout(LayoutKind.Sequential)]
        struct CompressionInfo { public uint Algorithm,Flags; }
        const uint FileProvider=2, Xpress16K=3, Lzx=1;
        [DllImport("Wofutil.dll",ExactSpelling=true)]
        [DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
        static extern int WofSetFileDataLocation(Microsoft.Win32.SafeHandles.SafeFileHandle file,
            uint provider,ref CompressionInfo info,uint length);
        internal sealed class CompactInstall {
            internal int Compressed,Skipped;
            bool unavailable;
            internal void TryCompress(FileStream output,string relative) {
                if(output.Length<65536 || !String.Equals(Path.GetDirectoryName(relative),"engine",StringComparison.OrdinalIgnoreCase))
                    return;
                bool video=String.Equals(relative,@"engine\ffmpeg.exe",StringComparison.OrdinalIgnoreCase);
                if(!video && !relative.EndsWith(".dll",StringComparison.OrdinalIgnoreCase))return;
                if(!unavailable) {
                    output.Flush();
                    var info=new CompressionInfo {Algorithm=video?Lzx:Xpress16K};
                    try {
                        if(WofSetFileDataLocation(output.SafeFileHandle,FileProvider,ref info,8)==0) {
                            Compressed++;
                            return;
                        }
                    } catch(DllNotFoundException) { unavailable=true; }
                      catch(EntryPointNotFoundException) { unavailable=true; }
                }
                // Unsupported volume or non-beneficial compression. The
                // extracted file is still complete and usable as-is.
                Skipped++;
            }
        }
        internal static string Normalize(string input,bool program) {
            string s=input.Trim().Replace('/','\\');
            bool drive=s.Length>=3 && s[1]==':' && s[2]=='\\' && Char.IsLetter(s[0]);
            bool unc=s.StartsWith(@"\\",StringComparison.Ordinal)&&!s.StartsWith(@"\\.",StringComparison.Ordinal)&&!s.StartsWith(@"\\?",StringComparison.Ordinal);
            if (!drive && (program || !unc)) throw new IOException(program?"Укажите полный локальный путь к папке программы.":"Укажите полный путь к папке снимков.");
            foreach (string part in s.Substring(drive?3:2).Split('\\')) {
                if (part.Length==0) continue;
                if (part.IndexOfAny(Path.GetInvalidFileNameChars())>=0 || part.EndsWith(".") || part.EndsWith(" "))
                    throw new IOException("В пути есть недопустимые символы.");
            }
            string path=Path.GetFullPath(s);
            if (path.Length>Path.GetPathRoot(path).Length) path=path.TrimEnd('\\');
            if (program && (path.Length==Path.GetPathRoot(path).Length || new DriveInfo(Path.GetPathRoot(path)).DriveType==DriveType.Network))
                throw new IOException("Выберите отдельную папку программы на локальном диске.");
            if (path.Length>(program?210:257)) throw new IOException("Путь слишком длинный. Выберите папку ближе к корню диска.");
            return path;
        }
        static void CheckTarget(string path) {
            if (File.Exists(path) || (Directory.Exists(path) && Directory.EnumerateFileSystemEntries(path).Any()))
                throw new IOException("В папке программы уже есть файлы. Выберите новую или пустую папку.");
            for (DirectoryInfo d=new DirectoryInfo(path);d!=null;d=d.Parent)
                if (d.Exists && (d.Attributes&FileAttributes.ReparsePoint)!=0)
                    throw new IOException("Для программы выберите локальную папку без ссылок и перенаправлений.");
        }
        static string Relative(string item) {
            string entry=item.Replace('/','\\');
            if (!entry.StartsWith("ShareY\\",StringComparison.Ordinal)) throw new InvalidDataException("Неизвестная структура пакета.");
            string name=entry.Substring(7).TrimEnd('\\');
            if (name.Length==0) return "";
            foreach(string part in name.Split('\\')) {
                if (part.Length==0 || part.EndsWith(".") || part.EndsWith(" ") || part.IndexOfAny(Path.GetInvalidFileNameChars())>=0 ||
                    Regex.IsMatch(part,@"^(?:NUL|PRN|AUX|CON|COM[0-9¹²³]|LPT[0-9¹²³])(?:\.|$)",RegexOptions.IgnoreCase|RegexOptions.CultureInvariant))
                    throw new InvalidDataException("Недопустимое имя в пакете.");
            }
            return name;
        }
        internal static string Install(Profile profile,string target,string shots,Stream payload,string digest,Action<int> progress,CompactInstall compact=null) {
            target=Normalize(target,true);shots=Normalize(shots,false);
            string prefix=target+"\\";
            if ((shots+"\\").StartsWith(prefix,StringComparison.OrdinalIgnoreCase) ||
                prefix.StartsWith(Path.GetDirectoryName(profile.Target)+"\\",StringComparison.OrdinalIgnoreCase))
                throw new IOException("Для программы и снимков выберите разные папки вне каталога настроек.");
            if (File.Exists(shots)) throw new IOException("Вместо папки для снимков указан файл.");
            CheckTarget(target);profile.CheckUnchanged();
            using (var sha=SHA256.Create()) {
                string got=BitConverter.ToString(sha.ComputeHash(payload)).Replace("-","");
                if (!String.Equals(got,digest,StringComparison.OrdinalIgnoreCase)) throw new InvalidDataException("Пакет повреждён. Скачайте установщик заново.");
            }
            payload.Position=0;
            using(var zip=new ZipArchive(payload,ZipArchiveMode.Read,true)) {
                var files=new Dictionary<string,ZipArchiveEntry>(StringComparer.OrdinalIgnoreCase);
                long total=0;
                foreach(var entry in zip.Entries) {
                    string relative=Relative(entry.FullName);
                    if (entry.Name=="" || entry.FullName.EndsWith("/"))continue;
                    if (relative.Length==0 || prefix.Length+relative.Length>=259)throw new IOException("Выберите более короткий путь для установки.");
                    if (files.ContainsKey(relative))throw new InvalidDataException("В пакете обнаружены одинаковые имена.");
                    total=checked(total+entry.Length);files.Add(relative,entry);
                }
                if (total<1 || total>2L*1024*1024*1024 || files.Count>12000 ||
                    !files.ContainsKey("ShareY.exe")||!files.ContainsKey(@"engine\LiteCapture.exe")||!files.ContainsKey(@"engine\LiteCapture.dll"))
                    throw new InvalidDataException("В пакете не хватает файлов ShareY.");
                var drive=new DriveInfo(Path.GetPathRoot(target));
                if (drive.AvailableFreeSpace<total+4194304)throw new IOException("Недостаточно места на диске для установки.");
                Directory.CreateDirectory(shots);
                Directory.CreateDirectory(target);CheckTarget(target);
                long done=0;int previous=-1;
                // Validate all entries before touching the target. Publish the
                // launcher last, and never replace a pre-existing file.
                foreach(var pair in files.OrderBy(p=>String.Equals(p.Key,"ShareY.exe",StringComparison.OrdinalIgnoreCase))) {
                    string output=Path.Combine(target,pair.Key);
                    var dir=Directory.CreateDirectory(Path.GetDirectoryName(output));
                    for (;dir!=null&&dir.FullName.Length>=target.Length;dir=dir.Parent)
                        if ((dir.Attributes&FileAttributes.ReparsePoint)!=0) throw new IOException("Папка установки была изменена.");
                    using(var input=pair.Value.Open())
                    using(var file=new FileStream(output,FileMode.CreateNew,compact==null?FileAccess.Write:FileAccess.ReadWrite,FileShare.None)) {
                        input.CopyTo(file,81920);
                        if (file.Length!=pair.Value.Length) throw new IOException("Не удалось полностью записать файл.");
                        if(compact!=null) {
                            if(pair.Key.Equals(@"engine\ffmpeg.exe",StringComparison.OrdinalIgnoreCase))progress(-1);
                            compact.TryCompress(file,pair.Key);
                        }
                    }
                    done+=pair.Value.Length;
                    int percent=5+(int)(90*done/total);
                    if (percent!=previous) {progress(percent);previous=percent;}
                }
            }
            string backup=profile.Save(shots);progress(100);return backup;
        }
        internal static string Run(Profile profile,string target,string shots,Action<int> progress,CompactInstall compact) {
            bool fresh;
            using(var guard=new Mutex(false,@"Local\ShareXLite_Menu_Windows_07",out fresh)) {
                if(!fresh)throw new IOException("Завершите работу ShareY или ShareX Lite через меню в трее и повторите установку.");
                var exe=Assembly.GetExecutingAssembly();
                string resource=exe.GetManifestResourceNames().Single(n=>n.StartsWith("Portable.",StringComparison.Ordinal));
                using(Stream payload=exe.GetManifestResourceStream(resource))
                    return Install(profile,target,shots,payload,resource.Split('.')[1],progress,compact);
            }
        }

        [ComImport,Guid("00021401-0000-0000-C000-000000000046")] class ShellLink {}
        [ComImport,Guid("000214F9-0000-0000-C000-000000000046"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        interface ILink {
            void GetPath();void GetIDList();void SetIDList();void GetDescription();void SetDescription([MarshalAs(UnmanagedType.LPWStr)]string description);
            void GetWorkingDirectory();void SetWorkingDirectory([MarshalAs(UnmanagedType.LPWStr)]string path);
            void GetArguments();void SetArguments();void GetHotkey();void SetHotkey();void GetShowCmd();void SetShowCmd();
            void GetIconLocation();void SetIconLocation([MarshalAs(UnmanagedType.LPWStr)]string icon,int index);
            void SetRelativePath();void Resolve();void SetPath([MarshalAs(UnmanagedType.LPWStr)]string path);
        }
        internal static void CreateShortcut(string program) {
            string desktop=Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory);
            if (!Directory.Exists(desktop))throw new IOException("Рабочий стол недоступен.");
            var link=(ILink)new ShellLink();
            try {
                string exe=Path.Combine(program,"ShareY.exe");
                link.SetPath(exe);link.SetWorkingDirectory(program);link.SetIconLocation(exe,0);link.SetDescription("ShareY "+Version);
                string temp=Path.Combine(desktop,"ShareY-"+Guid.NewGuid().ToString("N")+".lnk");
                ((IPersistFile)link).Save(temp,true);
                string name=Path.Combine(desktop,"ShareY.lnk");
                for(int i=2;File.Exists(name)||Directory.Exists(name);i++)name=Path.Combine(desktop,"ShareY ("+i+").lnk");
                File.Move(temp,name);
            } finally {Marshal.FinalReleaseComObject(link);}
        }
    }
}
