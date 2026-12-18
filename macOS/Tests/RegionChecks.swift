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
        let vectors = ["tool-text","copy-text","pin","pin-filled"]
        for name in vectors {
            try files.copyItem(at:IconPack.mono.root.appending(path:"sharey/\(name).svg"),to:source.appending(path:"\(name).svg"))
        }
        try invalid.write(to:source.appending(path:"unrelated.svg"))
        let first = try IconPack.install(pack,in:library)
        let second = try IconPack.install(pack,in:library)
        precondition(first != second && Set(IconPack.installed(in:library)) == [first,second])
        let installed = library.appending(path:first)
        let contents = try files.contentsOfDirectory(atPath:installed.appending(path:"sharey").path)
        precondition(Set(contents) == Set(["capture.png"] + vectors.map { $0 + ".svg" }))
        precondition(IconPack.image("capture",in:installed,custom:true)?.isTemplate == false)
        for name in vectors {
            precondition(IconPack.image(name,in:installed,custom:true)?.isTemplate == true)
        }
        let missing = UUID().uuidString
        for base in IconPack.builtins {
            let inherited = ShareIcons.glyph("tool-step",style:IconPack.custom.id,custom:missing,
                                             fallback:base.id,pixels:22)
            precondition(inherited?.pack == base)
            precondition(inherited?.image === ShareIcons.image("tool-step",style:base.id,pixels:22))
            if base.usesPixelGrid { precondition(inherited?.image.size.width == 22) }
        }
        precondition(ShareIcons.glyph("capture",style:IconPack.custom.id,custom:missing,
                                      fallback:IconPack.custom.id)?.pack == .classic)
    }

    @MainActor
    static func checkGrid(_ image:NSImage, pack:IconPack, name:String) {
        let key = pack.folder + "/" + name
        precondition(image.isTemplate == (pack != .retro), "Wrong tint mode for " + key)
        let tile = NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:16,pixelsHigh:16,bitsPerSample:8,
            samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:64,bitsPerPixel:32)!
        NSGraphicsContext.saveGraphicsState()
        defer { NSGraphicsContext.restoreGraphicsState() }
        let context = NSGraphicsContext(bitmapImageRep:tile)!
        NSGraphicsContext.current = context
        context.imageInterpolation = .none
        let bounds = CGRect(x:0,y:0,width:16,height:16)
        context.cgContext.clear(bounds)
        image.draw(in:bounds)
        let pixels = tile.bitmapData!
        for i in 0..<256 where pixels[4*i+3] != 0 {
            precondition(pixels[4*i+3] == 255, "Soft pixel in " + key)
            guard pack == .retro else { continue }
            let x = i%16, y = i/16
            let neighbors = [x > 0 ? i-1 : -1, x < 15 ? i+1 : -1, y > 0 ? i-16 : -1, y < 15 ? i+16 : -1]
            if neighbors.contains(where:{ $0 < 0 || pixels[$0*4+3] == 0 }) {
                precondition(pixels[i*4] < 32 && pixels[i*4+1] < 32 && pixels[i*4+2] < 48,
                             "Broken outline in \(key) at \(x), \(y)")
            }
        }
        if pack == .retro {
            // Solid sheets and badges must not show the toolbar behind the artwork.
            let interior: CGRect? = switch name {
            case "after-capture": CGRect(x:2,y:5,width:10,height:9)
            case "tool-step": CGRect(x:4,y:4,width:8,height:8)
            case "tool-pixelate": CGRect(x:2,y:2,width:11,height:11)
            default: nil
            }
            if let interior {
                for y in Int(interior.minY)..<Int(interior.maxY) {
                    for x in Int(interior.minX)..<Int(interior.maxX) {
                        precondition(pixels[(16*y+x)*4+3] == 255,"Hole in \(key) at \(x), \(y)")
                    }
                }
            }
        }

        // A fractional sidebar or preview size must preserve the total area of
        // the strokes. Nearest-neighbour scaling can double a one-pixel line.
        guard ["shortcuts","tool-magnify","tool-freehand"].contains(name) else { return }
        let cells = (0..<256).filter { pixels[$0*4+3] > 0 }.count
        for side in [18,22,36,44] {
            guard let scaled = ShareIcons.image(name,style:pack.id,pixels:side) else {
                preconditionFailure("Missing scaled icon " + key)
            }
            precondition(scaled.isTemplate == image.isTemplate && scaled.size == CGSize(width:side,height:side))
            let rep = NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:side,pixelsHigh:side,bitsPerSample:8,
                samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:side*4,bitsPerPixel:32)!
            let ctx = NSGraphicsContext(bitmapImageRep:rep)!
            NSGraphicsContext.current = ctx
            let rect = CGRect(x:0,y:0,width:side,height:side)
            ctx.cgContext.clear(rect)
            scaled.draw(in:rect)
            let data = rep.bitmapData!
            var alpha = 0
            for i in 0..<(side*side) { alpha += Int(data[4*i+3]) }
            let average = Double(alpha) / Double(side*side)
            precondition(abs(average - Double(cells)*255/256) <= 0.5, "Uneven scaling of \(key) at \(side)px")
        }
        precondition(ShareIcons.image(name,style:pack.id,pixels:32)?.size == image.size)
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
            var rendered = [Data:String]()
            let top = surface.pixelsHigh - row*(rows*30+8)
            NSColor(white:row%2 == 0 ? 0.13 : 0.20,alpha:1).setFill()
            NSRect(x:0,y:top-rows*30-8,width:surface.pixelsWide,height:rows*30+8).fill()
            (pack.folder as NSString).draw(at:NSPoint(x:8,y:top-rows*15-10),withAttributes:[
                .font:NSFont.systemFont(ofSize:13),.foregroundColor:NSColor.white])
            for (index,key) in keys.enumerated() {
                let id = "\(pack.folder)/\(key)"
                guard let icon = ShareIcons.image(key,style:pack.id) else { failures.append(id); continue }
                let pixel = pack.usesPixelGrid && key != "logo" && key != "tray"
                if pixel { checkGrid(icon,pack:pack,name:key) }
                // Render through AppKit. Decoding alone can succeed for an empty SVG.
                let tile = NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:24,pixelsHigh:24,
                    bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,
                    bytesPerRow:96,bitsPerPixel:32)!
                NSGraphicsContext.saveGraphicsState()
                let ctx = NSGraphicsContext(bitmapImageRep:tile)!
                NSGraphicsContext.current = ctx
                let rect = NSRect(x:0,y:0,width:24,height:24)
                ctx.cgContext.clear(rect)
                if pixel { ctx.imageInterpolation = .none }
                let size = ShareIcons.fittedSize(icon,inside:rect.width)
                icon.draw(in:CGRect(x:rect.midX-size.width/2,y:rect.midY-size.height/2,width:size.width,height:size.height))
                NSGraphicsContext.restoreGraphicsState()
                if (pack == .retro || pack == .classic) && ["back","forward","undo","redo","refresh"].contains(key) {
                    // Allow cool grey outlines, but keep navigation free of action colours.
                    let rgba = tile.bitmapData!
                    for i in stride(from:0,to:tile.bytesPerRow*tile.pixelsHigh,by:4) where rgba[i+3] > 200 {
                        let r = rgba[i], g = rgba[i+1], b = rgba[i+2]
                        if max(r,g,b) - min(r,g,b) > 40 {
                            failures.append("coloured navigation arrow " + id)
                            break
                        }
                    }
                }
                if key != "logo" && key != "tray" {
                    let data = Data(bytes:tile.bitmapData!,count:tile.bytesPerRow*tile.pixelsHigh)
                    if let other = rendered.updateValue(key,forKey:data) {
                        failures.append("duplicate \(id) and \(other)")
                    }
                }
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
                } else if pixel { NSGraphicsContext.current!.cgContext.draw(tile.cgImage!,in:target) }
                else { icon.draw(in:target) }
            }
        }
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"] {
            try surface.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+".icons.png"))
        }
        precondition(failures.isEmpty,"Icon validation failed: \(failures)")
        print("Rendered \(keys.count) roles in each of \(IconPack.builtins.count) icon packs.")
    }

    @MainActor
    static func checkQuickSelection(_ frame: CGImage, on screen: NSScreen) async throws {
        var prefs = Preferences()
        prefs[QUICK] = 1
        prefs[MAGNIFIER] = 1
        prefs[FRAME_RATIO] = 0
        let overlay = RegionEditor(image: frame, screen: screen, preferences: prefs, forceEdit: false, targets: [])
        defer { overlay.close() }
        let canvas = overlay.canvas, bar = overlay.bar
        let controls = bar.subviews.compactMap { $0 as? NSButton }.suffix(2)
        func buttonsVisible(_ visible: Bool) {
            precondition(controls.count == 2 && controls.allSatisfy { $0.isHidden != visible })
        }
        func mouse(_ kind: NSEvent.EventType, _ x: CGFloat, _ y: CGFloat) -> NSEvent {
            NSEvent.mouseEvent(with: kind, location: CGPoint(x:x,y:y), modifierFlags: [], timestamp: 0,
                windowNumber: overlay.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
        }
        func key(_ code: UInt16, down: Bool = true) -> NSEvent {
            NSEvent.keyEvent(with: down ? .keyDown : .keyUp, location: .zero, modifierFlags: [], timestamp: 0,
                windowNumber: overlay.windowNumber, context:nil, characters:"", charactersIgnoringModifiers:"",
                isARepeat:false, keyCode:code)!
        }
        buttonsVisible(false)
        bar.select(.arrow)
        buttonsVisible(true)
        bar.select(.regionRectangle)
        buttonsVisible(false)
        let box = bar.frame
        let bounds = canvas.bounds
        bar.onAccept = {}
        canvas.keyDown(with:key(4))
        precondition(bar.isHidden && canvas.barFrame == nil)
        let start = CGPoint(x:box.midX.rounded(), y:box.midY.rounded())
        precondition(overlay.contentView?.hitTest(start) === canvas)
        canvas.mouseDown(with:mouse(.leftMouseDown,start.x,start.y))
        canvas.mouseDragged(with:mouse(.leftMouseDragged,10,10))
        precondition(bar.isHidden)
        canvas.mouseUp(with:mouse(.leftMouseUp,10,10))
        precondition(!bar.isHidden && canvas.barFrame == bar.frame && canvas.hasCrop)
        canvas.undoMark()
        try await Task.sleep(for:.milliseconds(200))
        for point in [CGPoint.zero, CGPoint(x: bounds.maxX, y: bounds.maxY), CGPoint(x:box.midX,y:box.minY-1)] {
            let lens = canvas.loupe.frame(at:point,in:bounds,bar:box,hint:nil)
            precondition(bounds.contains(lens) && !lens.contains(point) && !lens.intersects(box))
        }
        let marker = CGPoint(x: 100, y: 310)
        let lens = canvas.loupe.frame(at: marker, in: bounds, bar: box, hint: nil)
        func sampleLens() throws -> Data {
            let bitmap = canvas.bitmapImageRepForCachingDisplay(in:lens)!
            canvas.cacheDisplay(in:lens,to:bitmap)
            return bitmap.representation(using:.png,properties:[:])!
        }
        canvas.updateCapturePointer(at:marker)
        let loupe = try sampleLens()
        canvas.keyDown(with:key(46))
        precondition(!canvas.magnifier)
        let plain = try sampleLens()
        precondition(loupe != plain, "Loupe must be visible without moving the mouse")
        canvas.keyDown(with:key(46))
        precondition(canvas.magnifier)
        canvas.changeZoom(2)
        let zoomed = try sampleLens()
        canvas.magnifier = false
        let bareZoom = try sampleLens()
        precondition(zoomed != bareZoom && zoomed != loupe, "The loupe must remain next to the cursor at a new zoom")
        canvas.magnifier = true
        canvas.changeZoom(1)
        let restored = try sampleLens()
        precondition(restored == loupe)
        for size in CaptureLoupe.sizes {
            let adjusted = CaptureLoupe(size:size, gridVisible:false)
            let corner = CGPoint(x:bounds.maxX,y:bounds.maxY)
            let position = adjusted.frame(at:corner,in:bounds,bar:box,hint:nil)
            precondition(bounds.contains(position) && !position.contains(corner))
            precondition(position.height == CGFloat(size * 13 + 32))
        }
        canvas.loupe = CaptureLoupe(gridVisible:false)
        let noGrid = try sampleLens()
        precondition(noGrid != loupe && noGrid != plain)
        canvas.loupe = CaptureLoupe()
        canvas.adjustLoupe(by:1,precise:false)
        precondition(canvas.loupe.cell == 10 && canvas.loupe.gridVisible)
        canvas.adjustLoupe(by:-14,precise:true)
        precondition(canvas.loupe.cell == 10)
        canvas.adjustLoupe(by:-14,precise:true)
        precondition(canvas.loupe.cell == 8)
        var accepted = 0
        bar.onAccept = { accepted += 1 }
        canvas.mouseDown(with:mouse(.leftMouseDown, 10, 0))
        let x = box.midX.rounded()
        for (distance, opacity): (CGFloat, CGFloat) in [(160,1),(92,0.5),(40,0),(0,0)] {
            canvas.mouseDragged(with:mouse(.leftMouseDragged,x,box.minY-distance))
            precondition(abs(bar.alphaValue - opacity) < 0.01)
        }
        precondition(bar.hitTest(CGPoint(x: x, y: box.midY)) == nil)
        canvas.mouseDragged(with:mouse(.leftMouseDragged,x,bounds.maxY))
        precondition(bar.alphaValue < 0.01)
        canvas.mouseUp(with:mouse(.leftMouseUp,x,bounds.maxY))
        let result = try canvas.result()
        precondition(accepted == 1 && result.height == frame.height && result.width == Int((x-10)*2))
        canvas.undoMark()
        buttonsVisible(false)
        canvas.keyDown(with:key(49))
        canvas.mouseDown(with:mouse(.leftMouseDown,100,110))
        canvas.mouseUp(with:mouse(.leftMouseUp,420,310))
        canvas.keyUp(with:key(49,down:false))
        precondition(accepted == 1 && canvas.hasCrop)
        buttonsVisible(true)
        let originalBox = canvas.selectedRegion!
        canvas.keyDown(with:key(124))
        precondition(canvas.selectedRegion == originalBox.offsetBy(dx:1,dy:0))
        canvas.keyDown(with:key(123))
        precondition(canvas.selectedRegion == originalBox)
        let obstructed = bar.frame.insetBy(dx:16,dy:6)
        bar.avoidSelection(obstructed)
        precondition(!bar.frame.intersects(obstructed) && canvas.bounds.contains(bar.frame))
        bar.avoidSelection(nil)
        canvas.keyDown(with:key(36))
        precondition(accepted == 2)
        canvas.mouseDown(with:mouse(.leftMouseDown,420,310))
        canvas.mouseDragged(with:mouse(.leftMouseDragged,x,bar.frame.midY))
        precondition(bar.alphaValue == 0)
        canvas.mouseUp(with:mouse(.leftMouseUp,x,bar.frame.midY))
        try await Task.sleep(for:.milliseconds(250))
        precondition(bar.alphaValue == 1)
        let forced = RegionEditor(image: frame, screen: screen, preferences: prefs, forceEdit: true, targets: [])
        precondition(!forced.canvas.quick && forced.bar.subviews.suffix(2).allSatisfy { !$0.isHidden })
        forced.close()
        if let id = ScreenCapture.displayID(for:screen) {
            let before = RegionEditor.repeatBox(on:id,image:frame)
            let isolated = RegionEditor(image:frame, screen:screen, preferences:prefs, forceEdit:true,
                                        targets:[], isolatedWindow:true)
            precondition(isolated.canvas.previousRegion == nil)
            isolated.canvas.append(Mark(tool:.regionRectangle,points:[.zero,CGPoint(x:40,y:50)],color:.white,width:1))
            isolated.bar.onAccept?()
            precondition(RegionEditor.repeatBox(on:id,image:frame) == before)
        }
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"] {
            try loupe.write(to:URL(fileURLWithPath:path+".loupe.png"))
        }
        print("Quick capture, Space, forced markup, toolbar fading, edge drag and stationary loupe passed.")
    }

    @MainActor
    static func checkRegion() async throws {
        let display = CGRect(x:-1600,y:-80,width:1600,height:1200)
        let rect = CGRect(x:50,y:70,width:600,height:360)
        let moved = rect.offsetBy(dx:-1200,dy:0)
        precondition(RetinaCapture.matches(moved,original:rect,display:display,scale:2))
        precondition(!RetinaCapture.matches(moved,original:rect,display:display,scale:1))
        precondition(!RetinaCapture.matches(moved.insetBy(dx:1,dy:0),original:rect,display:display,scale:2))
        precondition(!RetinaCapture.matches(rect,original:rect,display:display,scale:2))
        precondition(RetinaCapture.displaySize(for:CGSize(width:1440,height:2560)) != nil)
        precondition(RetinaCapture.displaySize(for:CGSize(width:5000,height:1400)) == nil)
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
        try await checkQuickSelection(frame, on: screen)
        let small = MarkCanvas(frame.cropping(to:CGRect(x:0,y:0,width:360,height:220))!)
        small.append(Mark(tool:.regionRectangle,points:[CGPoint(x:9,y:7),CGPoint(x:310,y:210)],color:.white,width:1))
        let selection = small.selectedRegion
        precondition(!small.adoptRetina(frame.cropping(to:CGRect(x:0,y:0,width:720,height:441))!))
        precondition(small.adoptRetina(frame.cropping(to:CGRect(x:0,y:0,width:720,height:440))!))
        for (factor,w,h): (CGFloat,Int,Int) in [(2,602,406),(4/3,401,271),(1,301,203),(2,602,406)] {
            small.selectOutput(factor)
            let crop = try small.result()
            precondition(crop.width == w && crop.height == h && small.selectedRegion == selection)
        }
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
        let plain = try canvas.renderExport(percent:200,filter:0)
        precondition(plain.remainingScale == 200 && plain.image.width == 640 && plain.image.height == 400)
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
        let detailed = try canvas.renderExport(percent:200,filter:3)
        precondition(detailed.remainingScale == 100 && detailed.image.width == 1280 && detailed.image.height == 800)
        let doubled = pixelCounts(detailed.image)
        precondition(doubled.red > 300 && doubled.white > 980000)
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
