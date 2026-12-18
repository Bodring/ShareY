import AppKit
import ImageIO

struct RenderRequest: Encodable {
    let type = "render"
    let x, y, w, h, percent, width, height: Int

    init(rect: CGRect, scale: Int) throws {
        guard (100...800).contains(scale), rect.width > 0, rect.height > 0,
              [rect.minX,rect.minY,rect.maxX,rect.maxY].allSatisfy({ (0...16384).contains($0) && $0.rounded() == $0 })
        else { throw CocoaError(.fileReadTooLarge) }
        x = Int(rect.minX)
        y = Int(rect.minY)
        w = Int(rect.width)
        h = Int(rect.height)
        percent = scale
        width = (w * scale + 50) / 100
        height = (h * scale + 50) / 100
        guard Self.valid(width, height) else { throw CocoaError(.fileReadTooLarge) }
    }

    static func valid(_ width: Int, _ height: Int) -> Bool {
        (1...16384).contains(width) && (1...16384).contains(height) && width * height <= 24_000_000
    }

    static func available(in rect:CGRect) -> [RenderRequest] {
        [100,150,200,300,400,600,800].compactMap { try? RenderRequest(rect:rect,scale:$0) }
    }
}

private final class CropPreview: NSView {
    let image: NSImage
    var anchor: CGPoint?
    var selection: CGRect? { didSet { cropChanged?(crop) } }
    var cropChanged: ((CGRect) -> Void)?
    override var isFlipped: Bool { true }

    init(_ input: CGImage) {
        let size = CGSize(width: input.width, height: input.height)
        image = NSImage(cgImage: input, size: size)
        let factor = min(520 / size.width, 320 / size.height)
        super.init(frame: CGRect(x: 0, y: 0, width: size.width * factor, height: size.height * factor))
    }
    required init?(coder: NSCoder) { nil }

    var crop: CGRect {
        let factor = image.size.width / bounds.width
        return (selection ?? bounds).applying(CGAffineTransform(scaleX: factor, y: factor))
            .integral.intersection(CGRect(origin: .zero, size: image.size))
    }

    override func mouseDown(with event: NSEvent) {
        anchor = convert(event.locationInWindow, from: nil)
        selection = nil
        needsDisplay = true
    }

    override func mouseDragged(with event: NSEvent) {
        guard let anchor else { return }
        let box = CaptureGeometry.region(from: anchor, to: convert(event.locationInWindow, from: nil), in: bounds)
        selection = box.isEmpty ? nil : box
        needsDisplay = true
    }

    override func draw(_ dirtyRect: NSRect) {
        image.draw(in: bounds, from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true, hints: nil)
        if let selection {
            let mask = NSBezierPath(rect: bounds)
            mask.appendRect(selection)
            mask.windingRule = .evenOdd
            NSColor.black.withAlphaComponent(0.5).setFill()
            mask.fill()
            NSColor.white.setStroke()
            NSBezierPath(rect: selection).stroke()
        }
    }
}

enum SourceRender {
    @MainActor
    static func choose(_ image: CGImage) throws -> RenderRequest? {
        let preview = CropPreview(image)
        let scale = NSPopUpButton()
        scale.autoenablesItems = false
        preview.cropChanged = { [weak scale] crop in
            guard let scale else { return }
            let sizes = RenderRequest.available(in:crop)
            let desired = scale.selectedItem?.tag ?? 200
            if scale.numberOfItems != sizes.count {
                scale.removeAllItems()
                for size in sizes {
                    scale.addItem(withTitle:"\(size.percent)%")
                    scale.lastItem?.tag = size.percent
                }
                if let value = sizes.last(where:{ $0.percent <= desired }) { scale.selectItem(withTag:value.percent) }
            }
            for (item,size) in zip(scale.itemArray,sizes) {
                item.title = "\(size.percent)% · \(size.width) × \(size.height) px"
            }
            scale.isEnabled = sizes.count > 1
        }
        preview.cropChanged?(preview.crop)
        scale.widthAnchor.constraint(greaterThanOrEqualToConstant:240).isActive = true
        let stack = NSStackView(views: [preview, scale])
        stack.orientation = .vertical
        preview.widthAnchor.constraint(equalToConstant: preview.frame.width).isActive = true
        preview.heightAnchor.constraint(equalToConstant: preview.frame.height).isActive = true
        stack.frame = CGRect(origin: .zero, size: stack.fittingSize)
        let alert = NSAlert()
        alert.messageText = uiString("Выберите область и масштаб")
        alert.informativeText = uiString("Потяните мышью для обрезки. Один щелчок вернёт исходную область.")
        alert.accessoryView = stack
        alert.addButton(withTitle: uiString("Открыть в редакторе"))
        alert.addButton(withTitle: uiString("Отмена"))
        NSApp.activate()
        guard alert.runModal() == .alertFirstButtonReturn else { return nil }
        guard let percent = scale.selectedItem?.tag else { throw CocoaError(.fileReadTooLarge) }
        return try RenderRequest(rect:preview.crop,scale:percent)
    }

    @MainActor
    static func pdf() throws -> CGImage? {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.pdf]
        guard panel.runModal() == .OK, let url = panel.url else { return nil }
        guard let document = CGPDFDocument(url as CFURL), document.isUnlocked, document.numberOfPages > 0 else {
            throw CocoaError(.fileReadCorruptFile)
        }
        var index = 1
        if document.numberOfPages > 1 {
            let alert = NSAlert()
            alert.messageText = "\(uiString("Страница PDF от 1 до")) \(document.numberOfPages)"
            let field = NSTextField(string: "1")
            field.frame = NSRect(x: 0, y: 0, width: 160, height: 26)
            alert.accessoryView = field
            alert.addButton(withTitle: uiString("Открыть"))
            alert.addButton(withTitle: uiString("Отмена"))
            guard alert.runModal() == .alertFirstButtonReturn else { return nil }
            index = field.integerValue
        }
        guard let page = document.page(at: index) else { throw CocoaError(.fileReadCorruptFile) }
        return try renderPage(page, select: choose)
    }

    @MainActor
    static func renderPage(_ page: CGPDFPage, select: (CGImage) throws -> RenderRequest?) throws -> CGImage? {
        let box = page.getBoxRect(.cropBox)
        let rotated = page.rotationAngle % 180 != 0
        let size = rotated ? CGSize(width: box.height, height: box.width) : box.size
        guard size.width.isFinite, size.height.isFinite, size.width > 0, size.height > 0 else {
            throw CocoaError(.fileReadCorruptFile)
        }
        let factor = min(2, 3000 / max(size.width, size.height))
        let full = CGRect(x: 0, y: 0, width: ceil(size.width * factor), height: ceil(size.height * factor))
        func render(_ request: RenderRequest) throws -> CGImage {
            guard let context = CGContext(data: nil, width: request.width, height: request.height,
                                          bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpaceCreateDeviceRGB(),
                                          bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue) else {
                throw CocoaError(.fileReadTooLarge)
            }
            context.setFillColor(CGColor(gray: 1, alpha: 1))
            context.fill(CGRect(x: 0, y: 0, width: request.width, height: request.height))
            context.scaleBy(x: CGFloat(request.width) / CGFloat(request.w), y: CGFloat(request.height) / CGFloat(request.h))
            context.translateBy(x: -CGFloat(request.x), y: CGFloat(request.y + request.h) - full.height)
            // Core Graphics can centre a small page at its original size in
            // a larger target. Apply the preview scale explicitly so crop
            // coordinates and PDF content refer to the same pixels.
            context.translateBy(x:(full.width - size.width*factor)/2, y:(full.height - size.height*factor)/2)
            context.scaleBy(x:factor,y:factor)
            context.concatenate(page.getDrawingTransform(.cropBox, rect:CGRect(origin:.zero,size:size),
                                                          rotate:0, preserveAspectRatio:true))
            context.drawPDFPage(page)
            guard let image = context.makeImage() else { throw CocoaError(.fileReadCorruptFile) }
            return image
        }
        let preview = try render(RenderRequest(rect: full, scale: 100))
        guard let selection = try select(preview) else { return nil }
        guard selection.x + selection.w <= preview.width, selection.y + selection.h <= preview.height
        else { throw CocoaError(.fileReadCorruptFile) }
        return try render(selection)
    }
}

enum BrowserHost {
    static let chromium = "chrome-extension://hbcfmjnpkalbhmkajkclhcehjihongek/"
    static let firefox = "render@sharey.local"
    static let vendors = ["Mozilla", "Google/Chrome", "Microsoft Edge", "Chromium"]
    static let name = "org.sharey.render"

    static var invoked: Bool {
        let args = CommandLine.arguments
        return (args.count > 1 && args[1] == chromium) ||
            (args.count == 3 && args[1].hasPrefix("/") && args[2] == firefox)
    }

    static func configure(vendor: String, enable: Bool) throws {
        guard vendors.contains(vendor), let executable = Bundle.main.executablePath else { throw CocoaError(.fileNoSuchFile) }
        let folder = URL.applicationSupportDirectory.appending(path: vendor + "/NativeMessagingHosts")
        let file = folder.appending(path: name + ".json")
        let isFirefox = vendor == "Mozilla"
        let manifest: [String: Any] = ["name": name, "description": "ShareY Render", "path": executable,
            "type": "stdio", isFirefox ? "allowed_extensions" : "allowed_origins": [isFirefox ? firefox : chromium]]
        let bytes = try JSONSerialization.data(withJSONObject: manifest, options: [.sortedKeys, .prettyPrinted])
        let manager = FileManager.default
        if manager.fileExists(atPath: file.path) {
            guard try file.resourceValues(forKeys: [.isSymbolicLinkKey]).isSymbolicLink != true,
                  try Data(contentsOf: file) == bytes else { throw CocoaError(.fileWriteFileExists) }
            if !enable { try manager.removeItem(at: file) }
        } else if enable {
            try manager.createDirectory(at: folder, withIntermediateDirectories: true)
            try bytes.write(to: file, options: .withoutOverwriting)
        }
    }

    static func receive(request: RenderRequest? = nil, input: FileHandle = .standardInput) async throws -> CGImage {
        func read(_ count: Int) throws -> Data {
            var data = Data()
            data.reserveCapacity(count)
            while data.count < count {
                guard let part = try input.read(upToCount: min(count - data.count,256 * 1024)), !part.isEmpty else {
                    throw CocoaError(.fileReadCorruptFile)
                }
                data.append(part)
            }
            return data
        }
        let size = try read(4).withUnsafeBytes { Int($0.loadUnaligned(as: UInt32.self).littleEndian) }
        guard (48...48 * 1024 * 1024).contains(size) else { throw CocoaError(.fileReadTooLarge) }
        let prefix = request == nil ? "preview " : "render "
        let data = try pngMessage(read(size),prefix:prefix)
        guard data.starts(with: [137, 80, 78, 71, 13, 10, 26, 10]),
              let source = CGImageSourceCreateWithData(data as CFData, nil),
              let props = CGImageSourceCopyPropertiesAtIndex(source, 0, nil) as? [CFString: Any],
              let width = props[kCGImagePropertyPixelWidth] as? Int, let height = props[kCGImagePropertyPixelHeight] as? Int,
              RenderRequest.valid(width, height), request == nil || (request?.width == width && request?.height == height),
              let image = CGImageSourceCreateImageAtIndex(source, 0, nil) else { throw CocoaError(.fileReadCorruptFile) }
        return image
    }

    // The browser normally sends one plain JSON string. Decode its ASCII
    // payload in place; JSON escape sequences still need the regular parser.
    static func pngMessage(_ message:Data,prefix:String) throws -> Data {
        let header = ("\"" + prefix).utf8
        // A JSON escape or nested quote is not valid strict Base64.
        if message.starts(with:header), message.last == 34,
           let bytes = Data(base64Encoded:message.dropFirst(header.count).dropLast()) { return bytes }
        let value = try JSONDecoder().decode(String.self,from:message)
        guard value.hasPrefix(prefix), let bytes = Data(base64Encoded:String(value.dropFirst(prefix.count)))
        else { throw CocoaError(.fileReadCorruptFile) }
        return bytes
    }

    static func send(_ response: some Encodable) throws {
        let bytes = try JSONEncoder().encode(response)
        let length = withUnsafeBytes(of: UInt32(bytes.count).littleEndian) { Data($0) }
        try FileHandle.standardOutput.write(contentsOf: length + bytes)
    }
}
