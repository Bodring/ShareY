import AppKit

extension Tool {
    private static let assets = Dictionary(uniqueKeysWithValues: allCases.map { tool in
        let name = tool.rawValue
        return (tool, "tool-" + name.dropFirst().reduce(String(name.prefix(1)).lowercased()) {
            $0 + ($1.isUppercase ? "-" : "") + $1.lowercased()
        })
    })
    var asset: String { Self.assets[self]! }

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

    static func fittedSize(_ image:NSImage, inside side:CGFloat) -> CGSize {
        let longest = max(image.size.width,image.size.height)
        guard longest > 0 else { return CGSize(width:side,height:side) }
        return CGSize(width:side*image.size.width/longest,height:side*image.size.height/longest)
    }

    // At fractional scales a destination pixel can straddle two source cells
    // on each axis. Measure the overlap in sixteenths, including alpha.
    private static func scaledGrid(_ grid:NSBitmapImageRep, side:Int) -> NSBitmapImageRep {
        guard let src = grid.bitmapData,
              let scaled = NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:side,pixelsHigh:side,
                  bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,
                  bytesPerRow:side*4,bitsPerPixel:32), let dst = scaled.bitmapData else { return grid }
        let spans = (0..<side).map { i in
            let start = i * 16 / side
            let overlap = max(0,(i+1)*16 - (start+1)*side)
            return (start:start, end:start + (overlap > 0 ? 1 : 0), weight:overlap)
        }
        let stride = grid.bytesPerRow, outputStride = scaled.bytesPerRow
        for (y,v) in spans.enumerated() {
            for (x,u) in spans.enumerated() {
                let a = v.start*stride, b = v.end*stride
                for c in 0..<4 {
                    let l = u.start*4+c, r = u.end*4+c
                    let top = Int(src[a+l])*(16-u.weight) + Int(src[a+r])*u.weight
                    let bottom = Int(src[b+l])*(16-u.weight) + Int(src[b+r])*u.weight
                    dst[y*outputStride+x*4+c] = UInt8((top*(16-v.weight) + bottom*v.weight + 128)/256)
                }
            }
        }
        return scaled
    }

    // Always resolve SVGs and 3x PNGs on the same native grid first.
    private static func pixelGrid(_ icon: NSImage, side:Int) -> NSImage {
        guard let bitmap = NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:16,pixelsHigh:16,
                    bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,
                    bytesPerRow:64,bitsPerPixel:32), let context = NSGraphicsContext(bitmapImageRep:bitmap)
        else { return icon }
        NSGraphicsContext.saveGraphicsState()
        defer { NSGraphicsContext.restoreGraphicsState() }
        NSGraphicsContext.current = context
        let rect = CGRect(x:0,y:0,width:16,height:16)
        context.cgContext.clear(rect)
        context.imageInterpolation = .none
        context.shouldAntialias = false
        icon.draw(in:rect,from:.zero,operation:.copy,fraction:1,respectFlipped:false,
                  hints:[.interpolation:NSImageInterpolation.none.rawValue])
        let output = side == 16 ? bitmap : scaledGrid(bitmap,side:side)
        guard let pixels = output.cgImage else { return icon }
        let result = NSImage(cgImage:pixels,size:CGSize(width:pixels.width,height:pixels.height))
        result.cacheMode = .never
        result.isTemplate = icon.isTemplate
        return result
    }

    private static let symbols: [String: String] = [
        "copy": "doc.on.doc", "copy-path": "link", "delete": "trash", "save": "square.and.arrow.down",
        "copy-text": "text.viewfinder", "pin": "pin", "pin-filled": "pin.fill",
        "maximize": "arrow.up.left.and.arrow.down.right", "minimize": "minus", "restore": "rectangle.on.rectangle",
        "menu": "line.3.horizontal", "dropdown": "chevron.down", "exit": "power", "hdr": "sun.max",
        "window": "rectangle.split.2x1", "tray": "camera.viewfinder", "star": "star", "star-filled": "star.fill",
        "folder-add": "folder.badge.plus",
        "capture": "camera", "capture-window": "macwindow.and.cursorarrow", "capture-monitor": "display", "region": "viewfinder",
        "record": "video", "record-stop": "stop.circle", "record-gif": "film", "eyedropper": "eyedropper",
        "settings": "slider.horizontal.3", "shortcuts": "keyboard", "folder-settings": "folder.fill.badge.gearshape",
        "open-folder": "folder", "format": "doc.richtext", "after-capture": "square.and.arrow.up",
        "recent": "photo.stack", "appearance": "paintpalette", "info": "info.circle", "open": "arrow.up.forward.square",
        "back": "arrow.left", "forward": "arrow.right", "toggle-sidebar": "sidebar.left", "submenu": "chevron.right",
        "refresh": "arrow.clockwise", "undo": "arrow.uturn.backward", "redo": "arrow.uturn.forward",
        "check": "checkmark", "close": "xmark", "tool-region-rectangle": "rectangle.dashed",
        "tool-region-ellipse": "circle.dashed", "tool-region-freehand": "lasso", "tool-select": "cursorarrow",
        "tool-rectangle": "rectangle", "tool-ellipse": "oval", "tool-line": "line.diagonal",
        "tool-arrow": "arrow.down.right", "tool-freehand": "pencil", "tool-text": "textformat",
        "tool-speech-balloon": "text.bubble", "tool-step": "1.circle.fill", "tool-image": "photo",
        "tool-clone": "square.on.square.dashed", "tool-emoji": "face.smiling", "tool-cursor": "hand.point.up",
        "tool-highlight": "highlighter", "tool-smart-eraser": "eraser", "tool-blur": "drop",
        "tool-pixelate": "square.grid.3x3", "tool-magnify": "plus.magnifyingglass", "tool-spotlight": "flashlight.on.fill"
    ]

    // Keep the basic variants for systems with an older SF Symbols catalogue.
    private static let basicSymbols = ["capture-window":"macwindow","folder-settings":"folder.badge.gearshape",
                                       "tool-clone":"square.on.square","recent":"photo.on.rectangle","open":"arrow.up.right"]

    static func image(_ name: String, style: Int, custom: String? = nil, fallback: Int? = nil,
                      pixels: Int = 16) -> NSImage? {
        glyph(name,style:style,custom:custom,fallback:fallback,pixels:pixels)?.image
    }

    // Return the source pack with the artwork. A partial custom pack can mix
    // its own SVGs with pixel icons or system symbols from the selected base.
    static func glyph(_ name:String, style:Int, custom:String? = nil, fallback:Int? = nil,
                      pixels:Int = 16) -> (image:NSImage, pack:IconPack)? {
        let pack = IconPack(rawValue:style) ?? .classic
        if pack == .custom {
            let choice = custom ?? UserDefaults.standard.string(forKey:"CustomIconPack") ?? ""
            let base = fallback ?? UserDefaults.standard.integer(forKey:"CustomIconBase")
            if !choice.isEmpty, !choice.hasPrefix("."), !choice.contains("/") {
                let key = "custom/\(choice)/\(name)" as NSString
                if let cached = cache.object(forKey:key) { return (cached,.custom) }
                if let artwork = IconPack.image(name,in:IconPack.library.appending(path:choice),custom:true) {
                    store(artwork,key:key)
                    return (artwork,.custom)
                }
            }
            let source = IconPack.builtins.first { $0.id == base } ?? .classic
            return glyph(name,style:source.id,pixels:pixels)
        }
        // The product logo and tray artwork are shared brand assets.
        if name == "logo" || (name == "tray" && pack != .apple) {
            let key = ("brand/" + name) as NSString
            if let image = cache.object(forKey:key) { return (image,.classic) }
            guard let image = IconPack.image(name,in:IconPack.classic.root) else { return nil }
            cache.setObject(image,forKey:key)
            return (image,.classic)
        }
        if pack == .apple {
            guard let symbol = symbols[name] else { return nil }
            let key = ("sf/" + symbol) as NSString
            if let image = cache.object(forKey:key) { return (image,.apple) }
            func systemImage(_ id:String) -> NSImage? { NSImage(systemSymbolName:id,accessibilityDescription:nil) }
            guard let image = systemImage(symbol) ?? basicSymbols[name].flatMap(systemImage) else { return nil }
            // Use the same optical weight in AppKit and SwiftUI at toolbar sizes.
            let result = image.withSymbolConfiguration(.init(pointSize:17,weight:.medium)) ?? image
            cache.setObject(result,forKey:key)
            return (result,.apple)
        }
        // Whole multiples share the exact same 16px image with nearest-neighbour drawing.
        let side = pack.usesPixelGrid && (17...64).contains(pixels) && !pixels.isMultiple(of:16) ? pixels : 16
        let key = "\(pack.id)/\(name)/\(side)" as NSString
        if let cached = cache.object(forKey:key) { return (cached,pack) }
        guard let artwork = IconPack.image(name,in:pack.root) else { return nil }
        let result = pack.usesPixelGrid ? pixelGrid(artwork,side:side) : artwork
        store(result,key:key)
        return (result,pack)
    }

    private static func store(_ result:NSImage, key:NSString) {
        cache.setObject(result,forKey:key,cost:Int(min(1024,result.size.width) * min(1024,result.size.height)) * 4)
    }
}
