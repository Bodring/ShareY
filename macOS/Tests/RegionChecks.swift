import AppKit

extension LaunchChecks {
    @MainActor
    static func checkPackImport() throws {
        let files = FileManager.default
        let temp = files.temporaryDirectory.appending(path:UUID().uuidString)
        let library = temp.appending(path:"Library")
        let pack = temp.appending(path:"Проба")
        let source = pack.appending(path:"sharey")
        try files.createDirectory(at:source,withIntermediateDirectories:true)
        defer { try? files.removeItem(at:temp) }
        let invalid = Data(#"<svg><image href="file:///invalid"/></svg>"#.utf8)
        try invalid.write(to:source.appending(path:"capture.svg"))
        do {
            _ = try IconPack.install(pack,in:library)
            preconditionFailure("Invalid pack was accepted")
        } catch IconPack.ImportError.empty {}
        try files.copyItem(at:IconPack.classic.root.appending(path:"sharey/capture.png"),to:source.appending(path:"capture.png"))
        try files.copyItem(at:IconPack.mono.root.appending(path:"sharey/tool-text.svg"),to:source.appending(path:"tool-text.svg"))
        try invalid.write(to:source.appending(path:"unrelated.svg"))
        let first = try IconPack.install(pack,in:library)
        let second = try IconPack.install(pack,in:library)
        precondition(first != second && Set(IconPack.installed(in:library)) == [first,second])
        let installed = library.appending(path:first)
        let contents = try files.contentsOfDirectory(atPath:installed.appending(path:"sharey").path)
        precondition(Set(contents) == ["capture.png","tool-text.svg"])
        precondition(IconPack.image("capture",in:installed,custom:true)?.isTemplate == false)
        precondition(IconPack.image("tool-text",in:installed,custom:true) != nil)
        precondition(ShareIcons.image("capture",style:IconPack.custom.id,custom:UUID().uuidString,fallback:0)?.isTemplate == false)
    }

    @MainActor
    static func checkIcons() throws {
        let keys = IconPack.roles.sorted()
        precondition(Set(keys).count == keys.count)
        let columns = 22, rows = (keys.count + columns - 1) / columns
        let surface = NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:columns*33+118,
            pixelsHigh:IconPack.builtins.count*(rows*30+8),bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,
            isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:0,bitsPerPixel:0)!
        let original = NSGraphicsContext.current
        NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep:surface)
        defer { NSGraphicsContext.current = original }
        var failures = [String]()
        for (row,pack) in IconPack.builtins.enumerated() {
            let top = surface.pixelsHigh - row*(rows*30+8)
            NSColor(white:row%2 == 0 ? 0.13 : 0.20,alpha:1).setFill()
            NSRect(x:0,y:top-rows*30-8,width:surface.pixelsWide,height:rows*30+8).fill()
            (pack.folder as NSString).draw(at:NSPoint(x:8,y:top-rows*15-10),withAttributes:[
                .font:NSFont.systemFont(ofSize:13),.foregroundColor:NSColor.white])
            for (index,key) in keys.enumerated() {
                let id = "\(pack.folder)/\(key)"
                guard let icon = ShareIcons.image(key,style:pack.id) else { failures.append(id); continue }
                // Render through AppKit. Decoding alone can succeed for an empty SVG.
                let tile = NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:24,pixelsHigh:24,
                    bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,
                    bytesPerRow:96,bitsPerPixel:32)!
                NSGraphicsContext.saveGraphicsState()
                let ctx = NSGraphicsContext(bitmapImageRep:tile)!
                NSGraphicsContext.current = ctx
                let rect = NSRect(x:0,y:0,width:24,height:24)
                ctx.cgContext.clear(rect)
                icon.draw(in:rect)
                NSGraphicsContext.restoreGraphicsState()
                if !stride(from:3,to:24*96,by:4).contains(where:{tile.bitmapData![$0] > 50}) {
                    failures.append("empty " + id)
                }
                let target = NSRect(x:112+(index%columns)*33,y:top-31-(index/columns)*30,width:24,height:24)
                if icon.isTemplate {
                    NSGraphicsContext.saveGraphicsState()
                    let context = NSGraphicsContext.current!.cgContext
                    context.clip(to:target,mask:tile.cgImage!)
                    NSColor.white.setFill()
                    target.fill()
                    NSGraphicsContext.restoreGraphicsState()
                } else { icon.draw(in:target) }
            }
        }
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"] {
            try surface.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+".icons.png"))
        }
        precondition(failures.isEmpty,"Missing or empty icons: \(failures)")
        print("Rendered \(keys.count) roles in each of \(IconPack.builtins.count) icon packs.")
    }

    @MainActor
    static func checkRegion() async throws {
        try checkIcons()
        let keys = Set(SectionID.allCases.map(\.icon) + Tool.ordered.map(\.asset) +
                       ["capture-window","capture-monitor","eyedropper","record-stop","back","forward",
                        "toggle-sidebar","submenu","open","open-folder","refresh","check","close"])
        for pack in IconPack.builtins {
            for name in keys {
                precondition(ShareIcons.image(name, style:pack.id) != nil, "\(name) in pack \(pack.folder)")
            }
        }
        for name in ["capture","eyedropper","record","settings","region","after-capture","folder-settings",
                     "appearance","shortcuts","record-gif"] {
            precondition(ShareIcons.image(name,style:0)?.isTemplate == false, "Missing colour in \(name)")
        }
        try checkPackImport()
        ShareIcons.clearCache()
        guard let screen = NSScreen.main else { throw CaptureFailure.displayUnavailable }
        let size = screen.frame.size
        let width = Int(size.width) * 2, height = Int(size.height) * 2
        let context = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: 0,
                                space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        context.setFillColor(CGColor(red: 0.18, green: 0.3, blue: 0.46, alpha: 1))
        context.fill(CGRect(x: 0, y: 0, width: width, height: height))
        context.setFillColor(CGColor(gray: 1, alpha: 1))
        context.fill(CGRect(x: 200, y: 220, width: 640, height: 400))
        let frame = context.makeImage()!
        var prefs = Preferences()
        prefs[QUICK] = 0
        prefs[FRAME_RATIO] = 0
        let overlay = RegionEditor(image: frame, screen: screen, preferences: prefs, forceEdit: false, targets: [])
        let canvas = overlay.canvas
        let bar = overlay.bar
        let buttons = bar.subviews.compactMap { $0 as? NSButton }
        precondition(buttons.count == 28 && canvas.tool == .regionRectangle)
        for width in [650, 1024, 1440] {
            bar.arrange(in: CGRect(x: 0, y: 0, width: width, height: 700), top: 12)
            precondition(bar.frame.width < CGFloat(width) && buttons.allSatisfy { bar.bounds.contains($0.frame) })
        }
        bar.arrange(in: canvas.bounds, top: 24)
        func mouse(_ kind: NSEvent.EventType, _ x: CGFloat, _ y: CGFloat, clicks: Int = 1) -> NSEvent {
            NSEvent.mouseEvent(with: kind, location: CGPoint(x: x, y: y), modifierFlags: [], timestamp: 0,
                               windowNumber: overlay.windowNumber, context: nil, eventNumber: 0, clickCount: clicks, pressure: 1)!
        }
        func drag(_ x: CGFloat, _ y: CGFloat, _ x2: CGFloat, _ y2: CGFloat) {
            canvas.mouseDown(with: mouse(.leftMouseDown, x, y))
            canvas.mouseDragged(with: mouse(.leftMouseDragged, x2, y2))
            canvas.mouseUp(with: mouse(.leftMouseUp, x2, y2))
        }
        drag(100, 110, 420, 310)
        let original = try canvas.result()
        precondition(original.width == 640 && original.height == 400 && canvas.hasCrop)
        drag(420, 310, 440, 320)
        let resized = try canvas.result()
        precondition(resized.width == 680 && resized.height == 420)
        canvas.undoMark()
        buttons[bar.visibleTools.firstIndex(of: .arrow)!].performClick(nil)
        precondition(canvas.tool == .arrow)
        drag(140, 150, 330, 255)
        let marked = try canvas.result()
        precondition(marked.width == original.width && marked.height == original.height)
        func pixelCounts(_ image: CGImage) -> (white: Int, red: Int) {
            let pixels = CGContext(data: nil, width: image.width, height: image.height, bitsPerComponent: 8,
                                   bytesPerRow: image.width * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                                   bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
            pixels.draw(image, in: CGRect(x: 0, y: 0, width: image.width, height: image.height))
            let data = pixels.data!.assumingMemoryBound(to: UInt8.self)
            var white = 0, red = 0
            for i in stride(from: 0, to: image.width * image.height * 4, by: 4) {
                if data[i] > 245 && data[i+1] > 245 { white += 1 }
                if data[i] > 190 && data[i+1] < 120 { red += 1 }
            }
            return (white, red)
        }
        precondition(pixelCounts(original).white == 640 * 400)
        let result = pixelCounts(marked)
        precondition(result.red > 100 && result.white > 245000)
        bar.select(.text)
        let panel = canvas.subviews.compactMap { $0 as? MarkInspector }.first!
        func choose(_ hint: String) {
            let button = panel.subviews.compactMap { $0 as? NSButton }.first { $0.toolTip == hint }
            precondition(button != nil, "Missing inspector option \(hint)")
            button?.performClick(nil)
            precondition(canvas.bounds.contains(panel.frame))
        }
        func preview(_ suffix: String, _ view: NSView, _ rect: CGRect) throws {
            guard let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"],
                  let bitmap = view.bitmapImageRepForCachingDisplay(in:rect) else { return }
            view.cacheDisplay(in:rect,to:bitmap)
            try bitmap.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+suffix+".png"))
        }
        for tool in [Tool.freehand,.text,.cursor,.spotlight] {
            bar.select(tool)
            let button = buttons[bar.visibleTools.firstIndex(of:tool)!]
            let x = canvas.convert(button.bounds,from:button).midX
            precondition(abs(panel.frame.midX-x) <= 1 || panel.frame.minX <= 3 || panel.frame.maxX >= canvas.bounds.maxX-3)
            precondition(!panel.frame.intersects(bar.frame))
            if tool == .freehand, let root = overlay.contentView {
                try preview(".alignment",root,bar.frame.union(panel.frame).insetBy(dx:-3,dy:-3))
            }
        }
        bar.select(.cursor)
        choose("Вид указателя")
        try preview(".cursors",panel,panel.bounds)
        bar.select(.text)
        func key(_ code: UInt16, shift: Bool = false) -> NSEvent {
            NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: shift ? [.shift] : [],
                             timestamp: 0, windowNumber: overlay.windowNumber, context: nil, characters: "\r",
                             charactersIgnoringModifiers: "\r", isARepeat: false, keyCode: code)!
        }
        canvas.mouseDown(with: mouse(.leftMouseDown, 123, 280))
        let editor = canvas.subviews.compactMap { $0 as? CaptionInput }.first!
        editor.insertText("Пример", replacementRange: NSRange(location: NSNotFound, length: 0))
        editor.keyDown(with: key(36, shift: true))
        editor.insertText("текста", replacementRange: NSRange(location: NSNotFound, length: 0))
        precondition(editor.string == "Пример\nтекста")
        choose("Размер")
        choose("48 px")
        for (name, keyPath) in [("Текст", \MarkStyle.ink), ("Обводка", \MarkStyle.outline), ("Заливка", \MarkStyle.fill)] {
            choose(name)
            let picker = panel.subviews.compactMap { $0 as? MarkColorPicker }.first!
            let point = picker.convert(CGPoint(x:110,y:160),to:nil)
            let before = editor.captionStyle[keyPath:keyPath]
            picker.mouseDown(with:mouse(.leftMouseDown,point.x,point.y))
            precondition(editor.captionStyle[keyPath:keyPath] != before)
            picker.mouseUp(with:mouse(.leftMouseUp,point.x,point.y))
            let alpha = panel.subviews.compactMap { $0 as? NSSlider }.first!
            alpha.doubleValue = 64
            _ = alpha.sendAction(alpha.action,to:alpha.target)
            precondition(abs(editor.captionStyle[keyPath:keyPath].alphaComponent - 0.64) < 0.01)
            precondition(editor.string == "Пример\nтекста")
            _ = panel.dismiss()
        }
        choose("Заливка")
        choose("#2196F3")
        choose("Текст")
        choose("#FFFFFF")
        choose("Обводка")
        choose("Чёрный")
        precondition(editor.superview === canvas && editor.captionStyle.outline == .black)
        precondition(editor.typingAttributes[.strokeWidth] == nil)
        try preview(".input",editor,editor.bounds)
        editor.keyDown(with: key(36))
        precondition(editor.superview == nil)
        let labelled = try canvas.result()
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"] {
            let bitmap = NSBitmapImageRep(cgImage:labelled)
            try bitmap.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+".label.png"))
        }
        let count = pixelCounts(labelled).white
        precondition(count < result.white - 5000)
        canvas.undoMark()
        let undone = try canvas.result()
        precondition(pixelCounts(undone).white == result.white)
        canvas.redoMark()
        bar.select(.select)
        canvas.mouseDown(with: mouse(.leftMouseDown, 140, 270, clicks: 2))
        let reopened = canvas.subviews.compactMap { $0 as? CaptionInput }.first!
        precondition(reopened.string == "Пример\nтекста")
        reopened.string = "Cancel"
        reopened.keyDown(with: key(53))
        let unchanged = try canvas.result()
        precondition(pixelCounts(unchanged).white == count)
        let originalLabel = canvas.marks.last!
        let outside = CGPoint(x:originalLabel.rect.maxX/2+9, y:originalLabel.rect.maxY/2+9)
        let cx = originalLabel.rect.midX/2, cy = originalLabel.rect.midY/2
        drag(outside.x,outside.y,cx+55,cy)
        let rotated = canvas.marks.last!
        precondition(abs(rotated.rotation)>0.4 && rotated.text == originalLabel.text)
        let fragment = CGRect(x:90,y:155,width:235,height:193)
        try preview(".rotation",canvas,fragment)
        // AppKit excludes the pointer from cached views. Composite the actual
        // hover cursor at its hotspot for the visual regression preview.
        let corner = CGPoint(x:rotated.rect.maxX+20,y:rotated.rect.maxY+20).applying(rotated.transform)
        let hover = CGPoint(x:corner.x/2,y:corner.y/2)
        canvas.mouseMoved(with:mouse(.mouseMoved,hover.x,hover.y))
        let cursor = NSCursor.current
        precondition(cursor === RotationCursor.at(rotated.cornerAngle(at:corner)))
        func cursorPreview(_ name: String, at hover: CGPoint, cursor: NSCursor) throws {
            if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"],
               let bitmap = canvas.bitmapImageRepForCachingDisplay(in:fragment) {
                canvas.cacheDisplay(in:fragment,to:bitmap)
                NSGraphicsContext.saveGraphicsState()
                NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep:bitmap)
                let origin = CGPoint(x:hover.x-fragment.minX-cursor.hotSpot.x,
                                     y:hover.y-fragment.minY-cursor.image.size.height+cursor.hotSpot.y)
                cursor.image.draw(at:origin,from:.zero,operation:.sourceOver,fraction:1)
                NSGraphicsContext.restoreGraphicsState()
                try bitmap.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+"."+name+".png"))
            }
        }
        try cursorPreview("hover", at:hover, cursor:cursor)
        let edge = CGPoint(x:rotated.rect.maxX,y:rotated.rect.midY).applying(rotated.transform)
        let handle = CGPoint(x:edge.x/2,y:edge.y/2)
        canvas.mouseMoved(with:mouse(.mouseMoved,handle.x,handle.y))
        precondition(NSCursor.current === ResizeCursor.at(rotated.rotation))
        try cursorPreview("resize", at:handle, cursor:NSCursor.current)
        canvas.mouseDown(with:mouse(.leftMouseDown,cx,cy,clicks:2))
        let rotatedEditor = canvas.subviews.compactMap { $0 as? CaptionInput }.first!
        precondition(abs(rotatedEditor.appliedRotation)>20)
        try preview(".rotating-input",canvas,fragment)
        rotatedEditor.keyDown(with:key(53))
        canvas.undoMark()
        precondition(canvas.marks.last!.rotation == 0)
        bar.select(.emoji)
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"],
           let bitmap = panel.bitmapImageRepForCachingDisplay(in: panel.bounds) {
            panel.cacheDisplay(in: panel.bounds, to: bitmap)
            try bitmap.representation(using: .png, properties: [:])?.write(to: URL(fileURLWithPath: path + ".emoji.png"))
        }
        choose("🚀")
        canvas.mouseDown(with: mouse(.leftMouseDown, 330, 170))
        precondition(!canvas.subviews.contains { $0 is CaptionInput })
        let stamp = try canvas.result()
        precondition(pixelCounts(stamp).white < count)
        bar.select(.text)
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"], let view = overlay.contentView,
           let bitmap = view.bitmapImageRepForCachingDisplay(in: view.bounds) {
            let top = bar.frame.union(panel.frame).insetBy(dx: -3, dy: -3)
            if let strip = view.bitmapImageRepForCachingDisplay(in: top) {
                view.cacheDisplay(in: top, to: strip)
                try strip.representation(using: .png, properties: [:])?.write(to: URL(fileURLWithPath: path + ".tools.png"))
            }
            view.cacheDisplay(in: view.bounds, to: bitmap)
            try bitmap.representation(using: .png, properties: [:])?.write(to: URL(fileURLWithPath: path + ".region.png"))
        }
        try checkTools(in: overlay)
        var accepted = false
        bar.onAccept = { accepted = true }
        buttons[buttons.count - 2].performClick(nil)
        precondition(accepted)
        var cancelled = false
        bar.onCancel = { cancelled = true }
        buttons.last!.performClick(nil)
        precondition(cancelled)
        overlay.close()
        print("Live colour, 12 cursor stamps, rotation and anchored controls verified.")
        print("Region: 22 tools, 7 icon styles, Retina crop, resize, undo, arrow pixels, inline captions, style, emoji, accept and cancel passed.")
    }
}
