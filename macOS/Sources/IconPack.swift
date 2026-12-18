import AppKit
import ImageIO

// Preserve existing macOS preferences (0, 1, 2) and the Windows IDs 4...7.
enum IconPack: Int, CaseIterable, Identifiable {
    case classic = 0, mono = 1, apple = 2, pixel = 4, hacker = 5, retro = 6, optics = 7, custom = 3
    var id: Int { rawValue }
    var usesPixelGrid: Bool { self == .pixel || self == .hacker || self == .retro }
    var folder: String {
        switch self {
        case .classic: "Classic"
        case .mono: "Mono"
        case .apple: "SF Symbols"
        case .pixel: "Pixelarticons"
        case .hacker: "HackerNoon"
        case .retro: "Retro16"
        case .optics: "Optics"
        case .custom: "Custom"
        }
    }
    var title: String {
        switch self {
        case .classic: "Классические"
        case .mono: "Линейные"
        case .apple: "Apple · SF Symbols"
        case .retro: "Retro 16"
        case .optics: "Оптика"
        case .custom: "Свой набор"
        default: folder
        }
    }
    static let builtins = allCases.filter { $0 != .custom }
    static var editorStyle: Int {
        let defaults = UserDefaults.standard
        let override = defaults.object(forKey:"EditorIconStyle") as? Int ?? -1
        return override < 0 ? defaults.integer(forKey:"IconStyle") : override
    }

    static let library = URL.applicationSupportDirectory.appending(path:"ShareY/IconPacks", directoryHint:.isDirectory)
    static let common: Set<String> = ["appearance","back","check","close","copy","copy-path","dropdown",
        "exit","folder-settings","forward","info","maximize","menu","minimize","open","open-folder",
        "refresh","restore","save","settings","shortcuts","submenu","toggle-sidebar","undo","redo","delete",
        "star","star-filled","folder-add"]
    static let actions = ["recent","capture","record","eyedropper","region","after-capture","format",
        "capture-window","capture-monitor","record-gif","record-stop","window","hdr","logo","tray",
        "copy-text","pin","pin-filled"]
    static var roles: [String] { Array(common) + actions + Tool.ordered.map(\.asset) }

    var root: URL {
        #if LAUNCH_CHECKS
        let project = URL(fileURLWithPath:#filePath).deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
        return project.appending(path:self == .classic ? "IconPacks/Templates/Classic" : "src/IconSources/" + folder)
        #else
        return Bundle.main.bundleURL.appending(path:"Contents/Resources/Icons/" + folder)
        #endif
    }

    static func validDirectory(_ url: URL) -> Bool {
        guard let info = try? url.resourceValues(forKeys:[.isDirectoryKey,.isSymbolicLinkKey]) else { return false }
        return info.isDirectory == true && info.isSymbolicLink != true
    }

    static func installed(in folder: URL = library) -> [String] {
        let entries = (try? FileManager.default.contentsOfDirectory(at:folder, includingPropertiesForKeys:[.isDirectoryKey],
                                                                     options:[.skipsHiddenFiles])) ?? []
        return entries.filter { entry in
            validDirectory(entry) && ["common","sharey"].contains { validDirectory(entry.appending(path:$0)) }
        }.map(\.lastPathComponent).sorted { $0.localizedStandardCompare($1) == .orderedAscending }
    }

    // Validate only known roles. Unrelated files in a folder are never loaded.
    @MainActor static func image(_ name: String, in folder: URL, custom: Bool = false) -> NSImage? {
        resource(name, in:folder, custom:custom)?.image
    }

    @MainActor private static func resource(_ name: String, in folder: URL, custom: Bool)
        -> (image: NSImage, data: Data, filename: String)? {
        let sub = folder.appending(path:common.contains(name) ? "common" : "sharey")
        if custom && (!validDirectory(folder) || !validDirectory(sub)) { return nil }
        for ext in ["svg","png"] {
            let file = sub.appending(path:name + "." + ext)
            guard let info = try? file.resourceValues(forKeys:[.isRegularFileKey,.isSymbolicLinkKey,.fileSizeKey]),
                  info.isRegularFile == true, info.isSymbolicLink != true,
                  let size = info.fileSize, size > 0, size <= (ext == "png" ? 1048576 : 131072),
                  let data = try? Data(contentsOf:file) else { continue }
            if ext == "svg" {
                guard var svg = String(data:data,encoding:.utf8), svg.contains("<svg") else { continue }
                if custom {
                    let lower = svg.lowercased()
                    guard !["<!doctype","<!entity","<script","<image","<foreignobject","@import","href=","<?xml-stylesheet"].contains(where:lower.contains),
                          lower.range(of:#"url\s*\(\s*[^#\s]|href\s*="#,options:.regularExpression) == nil else { continue }
                }
                let template = svg.contains("currentColor") && !svg.contains("#")
                svg = svg.replacingOccurrences(of:"currentColor",with:"#e9ecf2")
                guard let image = NSImage(data:Data(svg.utf8)), image.isValid,
                      image.size.width > 0, image.size.height > 0 else { continue }
                image.isTemplate = template
                return (image,data,file.lastPathComponent)
            }
            guard data.starts(with:[137,80,78,71,13,10,26,10]),
                  let source = CGImageSourceCreateWithData(data as CFData,nil),
                  let properties = CGImageSourceCopyPropertiesAtIndex(source,0,nil) as? [CFString:Any],
                  let w = properties[kCGImagePropertyPixelWidth] as? Int, let h = properties[kCGImagePropertyPixelHeight] as? Int,
                  w <= 1024, h <= 1024, let bitmap = CGImageSourceCreateImageAtIndex(source,0,nil) else { continue }
            return (NSImage(cgImage:bitmap,size:NSSize(width:w,height:h)),data,file.lastPathComponent)
        }
        return nil
    }

    enum ImportError: LocalizedError {
        case empty
        var errorDescription: String? {
            "Не найдено подходящих значков. Выберите папку набора ShareY с подпапкой common или sharey."
        }
    }

    @MainActor static func install(_ folder: URL, in library: URL = IconPack.library) throws -> String {
        let files = FileManager.default
        let name = folder.lastPathComponent
        guard validDirectory(folder), !name.isEmpty, !name.hasPrefix("."), name != "/" else { throw ImportError.empty }
        try files.createDirectory(at:library,withIntermediateDirectories:true)
        let staging = library.appending(path:"." + UUID().uuidString)
        try files.createDirectory(at:staging,withIntermediateDirectories:false)
        defer { try? files.removeItem(at:staging) }
        var count = 0
        for role in Set(roles) {
            guard let item = resource(role,in:folder,custom:true) else { continue }
            let target = staging.appending(path:common.contains(role) ? "common" : "sharey")
            try files.createDirectory(at:target,withIntermediateDirectories:true)
            try item.data.write(to:target.appending(path:item.filename))
            count += 1
        }
        guard count > 0 else { throw ImportError.empty }
        if folder.deletingLastPathComponent().standardizedFileURL.path == library.standardizedFileURL.path { return name }
        var result = name
        var suffix = 2
        while files.fileExists(atPath:library.appending(path:result).path) {
            result = "\(name) (\(suffix))"
            suffix += 1
        }
        try files.moveItem(at:staging,to:library.appending(path:result))
        return result
    }
}
