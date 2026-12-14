import AppKit

extension Tool {
    var asset: String {
        "tool-" + rawValue.dropFirst().reduce(String(rawValue.prefix(1)).lowercased()) {
            $0 + ($1.isUppercase ? "-" : "") + $1.lowercased()
        }
    }

    var hint: String {
        if self == .select { return title + " · V\n" + uiString("Shift + щелчок или рамка — несколько объектов") + "\n⌘A — " + uiString("Выбрать все объекты") }
        let keys: [Tool: String] = [.regionRectangle: "S", .select: "V", .arrow: "A", .freehand: "P",
                                    .text: "T", .eraser: "E", .blur: "B"]
        return title + (keys[self].map { "   ·   " + $0 } ?? "")
    }
}

@MainActor
enum ShareIcons {
    private static let cache: NSCache<NSString,NSImage> = {
        let cache = NSCache<NSString,NSImage>()
        cache.countLimit = 128
        cache.totalCostLimit = 8 * 1024 * 1024
        return cache
    }()
    static func clearCache() { cache.removeAllObjects() }

    private static let symbols: [String: String] = [
        "copy": "doc.on.doc", "copy-path": "link", "delete": "trash", "save": "square.and.arrow.down",
        "maximize": "arrow.up.left.and.arrow.down.right", "minimize": "minus", "restore": "rectangle.on.rectangle",
        "menu": "line.3.horizontal", "dropdown": "chevron.down", "exit": "power", "hdr": "sun.max",
        "window": "macwindow", "tray": "camera.viewfinder", "star": "star", "star-filled": "star.fill",
        "folder-add": "folder.badge.plus",
        "capture": "camera", "capture-window": "macwindow", "capture-monitor": "display", "region": "viewfinder",
        "record": "video", "record-stop": "stop.circle", "record-gif": "film", "eyedropper": "eyedropper",
        "settings": "slider.horizontal.3", "shortcuts": "keyboard", "folder-settings": "folder.badge.gearshape",
        "open-folder": "folder", "format": "photo", "after-capture": "square.and.arrow.up",
        "recent": "photo.on.rectangle", "appearance": "paintpalette", "info": "info.circle", "open": "arrow.up.right",
        "back": "chevron.left", "forward": "chevron.right", "toggle-sidebar": "sidebar.left", "submenu": "chevron.right",
        "refresh": "arrow.clockwise", "undo": "arrow.uturn.backward", "redo": "arrow.uturn.forward",
        "check": "checkmark", "close": "xmark", "tool-region-rectangle": "rectangle.dashed",
        "tool-region-ellipse": "circle.dashed", "tool-region-freehand": "lasso", "tool-select": "cursorarrow",
        "tool-rectangle": "rectangle", "tool-ellipse": "oval", "tool-line": "line.diagonal",
        "tool-arrow": "arrow.down.right", "tool-freehand": "pencil", "tool-text": "textformat",
        "tool-speech-balloon": "text.bubble", "tool-step": "1.circle", "tool-image": "photo",
        "tool-clone": "square.on.square", "tool-emoji": "face.smiling", "tool-cursor": "cursorarrow.click",
        "tool-highlight": "highlighter", "tool-smart-eraser": "eraser", "tool-blur": "drop",
        "tool-pixelate": "square.grid.3x3", "tool-magnify": "plus.magnifyingglass", "tool-spotlight": "flashlight.on.fill"
    ]

    static func image(_ name: String, style: Int, custom: String? = nil, fallback: Int? = nil) -> NSImage? {
        let pack = IconPack(rawValue:style) ?? .classic
        // The product logo and tray artwork are shared brand assets.
        if pack != .custom && (name == "logo" || (name == "tray" && pack != .apple)) {
            let key = ("brand/" + name) as NSString
            if let image = cache.object(forKey:key) { return image }
            guard let image = IconPack.image(name,in:IconPack.classic.root) else { return nil }
            cache.setObject(image,forKey:key)
            return image
        }
        if pack == .apple {
            guard let symbol = symbols[name] else { return nil }
            return NSImage(systemSymbolName:symbol,accessibilityDescription:nil)
        }
        var folder = pack.root
        var base = 0
        if pack == .custom {
            let choice = custom ?? UserDefaults.standard.string(forKey:"CustomIconPack") ?? ""
            base = fallback ?? UserDefaults.standard.integer(forKey:"CustomIconBase")
            if !IconPack.builtins.contains(where:{ $0.id == base }) { base = 0 }
            guard !choice.isEmpty, !choice.hasPrefix("."), !choice.contains("/") else { return image(name,style:base) }
            folder = IconPack.library.appending(path:choice)
        }
        let key = "\(folder.path)/\(name)/\(base)" as NSString
        if let cached = cache.object(forKey:key) { return cached }
        guard let result = IconPack.image(name,in:folder,custom:pack == .custom) else {
            // Partial user packs inherit the user's explicit base. Built-in
            // packs never silently borrow artwork from another family.
            return pack == .custom ? image(name,style:base) : nil
        }
        cache.setObject(result,forKey:key,cost:Int(min(1024,result.size.width) * min(1024,result.size.height)) * 4)
        return result
    }
}
