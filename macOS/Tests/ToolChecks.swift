import AppKit

extension LaunchChecks {
    @MainActor static func checkTools(in overlay: RegionEditor) throws {
        // Plain export returns the original image. Use the same sRGB space as
        // annotated export so exact NSColor comparisons test the pixels.
        let context = CGContext(data: nil,width: 640,height: 400,bitsPerComponent: 8,bytesPerRow: 0,
                                space: CGColorSpace(name: CGColorSpace.sRGB)!,bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        for x in stride(from: 0,to: 640,by: 10) {
            context.setFillColor(CGColor(red: CGFloat(x%230)/255,green: 0.4,blue: 0.8,alpha: 1))
            context.fill(CGRect(x:x,y:0,width:10,height:400))
        }
        context.setFillColor(CGColor(gray:1,alpha:1))
        context.fill(CGRect(x:135,y:135,width:60,height:60))
        let image = context.makeImage()!
        let canvas = MarkCanvas(image)
        canvas.isCapture = true
        let suite = "ShareY.Tests.\(UUID())"
        let store = UserDefaults(suiteName:suite)!
        defer { store.removePersistentDomain(forName:suite) }
        canvas.styleStore = store
        overlay.contentView?.addSubview(canvas)
        defer { canvas.removeFromSuperview() }
        func event(_ type: NSEvent.EventType, _ x: CGFloat, _ y: CGFloat, _ modifiers: NSEvent.ModifierFlags = [], clicks: Int = 1) -> NSEvent {
            NSEvent.mouseEvent(with:type,location:CGPoint(x:x,y:y),modifierFlags:modifiers,timestamp:0,
                               windowNumber:overlay.windowNumber,context:nil,eventNumber:0,clickCount:clicks,pressure:1)!
        }
        func key(_ code: UInt16, _ flags: NSEvent.ModifierFlags = []) -> NSEvent {
            NSEvent.keyEvent(with:.keyDown,location:.zero,modifierFlags:flags,timestamp:0,windowNumber:overlay.windowNumber,
                             context:nil,characters:"",charactersIgnoringModifiers:"",isARepeat:false,keyCode:code)!
        }
        func drag(_ x: CGFloat, _ y: CGFloat, _ u: CGFloat, _ v: CGFloat, _ modifiers: NSEvent.ModifierFlags = []) {
            canvas.mouseDown(with:event(.leftMouseDown,x,y,modifiers))
            canvas.mouseDragged(with:event(.leftMouseDragged,u,v,modifiers))
            canvas.mouseUp(with:event(.leftMouseUp,u,v,modifiers))
        }
        func click(_ x: CGFloat, _ y: CGFloat) { drag(x,y,x,y) }
        func pixels() throws -> Data {
            let image = try canvas.result()
            let output = CGContext(data:nil,width:image.width,height:image.height,bitsPerComponent:8,
                                   bytesPerRow:image.width*4,space:CGColorSpaceCreateDeviceRGB(),
                                   bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
            output.draw(image,in:CGRect(x:0,y:0,width:image.width,height:image.height))
            return Data(bytes:output.data!,count:image.width*image.height*4)
        }
        func panel() -> MarkInspector { canvas.subviews.compactMap { $0 as? MarkInspector }.first! }
        func choose(_ hint: String) {
            let button = panel().subviews.compactMap { $0 as? NSButton }.first { $0.toolTip == hint }
            precondition(button != nil, "No \(hint) on \(canvas.tool)")
            button?.performClick(nil)
        }

        // Check the baseline and outline in the live editor and in export.
        let captionCanvas = MarkCanvas(image)
        captionCanvas.styleStore = nil
        overlay.contentView?.addSubview(captionCanvas)
        captionCanvas.tool = .text
        var ink = MarkStyle()
        ink.size = 36
        ink.ink = NSColor(srgbRed:1, green:0.28, blue:0.28, alpha:1)
        ink.fill = .red
        ink.outline = .black
        ink.thickness = 4
        captionCanvas.applyStyle(ink, persist:false)
        captionCanvas.mouseDown(with:event(.leftMouseDown,55,245))
        let input = captionCanvas.subviews.compactMap { $0 as? CaptionInput }.first!
        input.insertText("wqwqwqwq",replacementRange:NSRange(location:NSNotFound,length:0))
        func checkOutline(_ bitmap: NSBitmapImageRep, scale: CGFloat) {
            // The live bitmap uses the current display profile. Sample the
            // red background inside the border rather than assuming sRGB.
            let background = bitmap.colorAt(x:bitmap.pixelsWide/2,y:Int(3*scale))!.usingColorSpace(.sRGB)!
            var fill = CGRect.null, stroke = CGRect.null
            for y in 0..<bitmap.pixelsHigh {
                for x in 0..<bitmap.pixelsWide {
                    guard let color = bitmap.colorAt(x:x,y:y)?.usingColorSpace(.sRGB), color.alphaComponent > 0.9 else { continue }
                    let pixel = CGRect(x:x,y:y,width:1,height:1)
                    // A cyan focus border also has very little red. Only count black ink.
                    if max(color.redComponent, color.greenComponent, color.blueComponent) < 0.25 {
                        stroke = stroke.union(pixel)
                    }
                    if color.redComponent > background.redComponent * 0.85 && color.blueComponent > background.blueComponent + 0.1 && color.blueComponent < 0.7 {
                        fill = fill.union(pixel)
                    }
                }
            }
            precondition(!stroke.isNull && !fill.isNull)
            let margins = [fill.minX-stroke.minX, stroke.maxX-fill.maxX, fill.minY-stroke.minY, stroke.maxY-fill.maxY]
            precondition(margins.allSatisfy { abs($0-ink.thickness*scale) <= 1.1 }, "Outline margins \(margins) at \(scale)x")
        }
        // Keep red near zero on both P3 and sRGB displays, as on the CI runner.
        input.layer?.borderColor = NSColor(displayP3Red:0, green:0.8, blue:0.93, alpha:1).cgColor
        let bitmap = input.bitmapImageRepForCachingDisplay(in:input.bounds)!
        input.cacheDisplay(in:input.bounds,to:bitmap)
        checkOutline(bitmap,scale:CGFloat(bitmap.pixelsWide)/input.bounds.width)
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"] {
            try bitmap.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+".outline-input.png"))
        }
        input.keyDown(with:key(36))
        let exportedCaption = try captionCanvas.result()
        let frame = captionCanvas.marks.last!.rect.integral
        let captionSample = exportedCaption.cropping(to:CGRect(x:frame.minX,y:400-frame.maxY,width:frame.width,height:frame.height))!
        checkOutline(NSBitmapImageRep(cgImage:captionSample),scale:1)
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"] {
            try NSBitmapImageRep(cgImage:captionSample).representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+".outline.png"))
        }
        captionCanvas.removeFromSuperview()

        // Temporary crop shading stays behind marks. The explicit spotlight
        // overlays the entire drawing, both during the gesture and on export.
        let layers = MarkCanvas(image)
        layers.styleStore = store
        overlay.contentView?.addSubview(layers)
        var solid = Mark(tool:.rectangle,points:[CGPoint(x:80,y:150),CGPoint(x:330,y:250)],color:.red,width:0)
        solid.style.fill = NSColor(srgbRed:1,green:0,blue:0,alpha:1)
        layers.append(solid)
        func previewLayers() -> NSBitmapImageRep {
            layers.needsDisplay = true
            let bitmap = layers.bitmapImageRepForCachingDisplay(in:layers.bounds)!
            layers.cacheDisplay(in:layers.bounds,to:bitmap)
            return bitmap
        }
        func pixel(_ bitmap: NSBitmapImageRep, _ x: Int) -> NSColor {
            bitmap.colorAt(x:x*bitmap.pixelsWide/640,y:bitmap.pixelsHigh/2)!
        }
        let reference = previewLayers()
        let red = pixel(reference,120)
        precondition(red.usingColorSpace(.sRGB)!.redComponent > 0.8)
        layers.isCapture = true
        let beforeCrop = previewLayers()
        precondition(pixel(beforeCrop,120) == red && pixel(beforeCrop,40) != pixel(reference,40))
        layers.append(Mark(tool:.regionRectangle,points:[CGPoint(x:200,y:50),CGPoint(x:600,y:350)],color:.red,width:2))
        let cropOnly = previewLayers()
        precondition(pixel(cropOnly,120) == red && pixel(cropOnly,280) == red)
        layers.tool = .spotlight
        layers.mouseDown(with:event(.leftMouseDown,225,110))
        layers.mouseDragged(with:event(.leftMouseDragged,287,290))
        let pending = previewLayers()
        precondition(pixel(pending,120) != red && pixel(pending,260) == red)
        layers.mouseUp(with:event(.leftMouseUp,287,290))
        layers.tool = .select
        let shaded = previewLayers()
        precondition(pixel(shaded,120) == pixel(pending,120) && pixel(shaded,260) == red)
        precondition(pixel(shaded,120) == pixel(shaded,315))
        let cropped = try layers.result()
        precondition(cropped.width == 400 && cropped.height == 300)
        let exported = NSBitmapImageRep(cgImage:cropped)
        precondition(exported.colorAt(x:60,y:150)!.usingColorSpace(.sRGB)!.redComponent > 0.94)
        precondition(exported.colorAt(x:115,y:150)!.usingColorSpace(.sRGB)!.redComponent < 0.75)
        layers.undoMark()
        precondition(pixel(previewLayers(),315) == red)
        layers.redoMark()
        precondition(pixel(previewLayers(),315) == pixel(shaded,315))
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"] {
            try shaded.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+".shade.png"))
        }
        // The crop and spotlight are between red and green in the model.
        // One step skips both and the selected object follows every change.
        var green = solid
        green.points = [CGPoint(x:230,y:115), CGPoint(x:380,y:285)]
        green.style.fill = NSColor(srgbRed:0,green:1,blue:0,alpha:1)
        var blue = green
        blue.points = [CGPoint(x:270,y:170), CGPoint(x:420,y:230)]
        blue.style.fill = NSColor(srgbRed:0,green:0,blue:1,alpha:1)
        layers.append(green)
        layers.append(blue)
        layers.tool = .select
        func selectLayer(_ x: CGFloat) {
            layers.mouseDown(with:event(.leftMouseDown,x,200))
            layers.mouseUp(with:event(.leftMouseUp,x,200))
        }
        func checkLayers(_ order: [NSColor], _ selected: NSColor) throws {
            precondition(layers.marks.filter { $0.tool.isLayer }.map { $0.style.fill } == order)
            precondition(layers.marks[layers.selection!].style.fill == selected)
            let result = try layers.result()
            precondition(result.width == 400 && result.height == 300)
            // Compare the overlap with a portion of the same mark that is
            // never obscured, independent of display colour management.
            let bitmap = NSBitmapImageRep(cgImage:result)
            let reference: NSColor
            if order.last == solid.style.fill { reference = bitmap.colorAt(x:15,y:150)! }
            else if order.last == green.style.fill { reference = bitmap.colorAt(x:100,y:85)! }
            else { reference = bitmap.colorAt(x:200,y:150)! }
            precondition(bitmap.colorAt(x:100,y:150) == reference)
            // All three marks overlap on both sides of the spotlight edge.
            precondition(bitmap.colorAt(x:80,y:150) != reference)
        }
        let r = solid.style.fill, g = green.style.fill, b = blue.style.fill
        // The later blue object crosses the lit edge. Its outer end stays dim.
        let overlap = previewLayers()
        precondition(pixel(overlap,280).usingColorSpace(.sRGB)!.blueComponent >
                     pixel(overlap,400).usingColorSpace(.sRGB)!.blueComponent + 0.2)
        layers.mouseDown(with:event(.leftMouseDown,225,200))
        layers.mouseDragged(with:event(.leftMouseDragged,235,200))
        layers.mouseUp(with:event(.leftMouseUp,235,200))
        let movedLight = layers.marks[layers.selection!]
        precondition(movedLight.tool == .spotlight && movedLight.rect.minX == 235)
        layers.undoMark()
        selectLayer(280)
        try checkLayers([r,g,b],b)
        selectLayer(120)
        try checkLayers([r,g,b],r)
        let menu = layers.layerMenu(for:layers.selection!)
        precondition(menu.items.map(\.isEnabled) == [true,true,false,false])
        precondition(!layers.performKeyEquivalent(with:key(30,[.option,.command])))
        precondition(layers.performKeyEquivalent(with:key(30,.command)))
        try checkLayers([g,r,b],r)
        layers.keyDown(with:key(33,.command))
        try checkLayers([r,g,b],r)
        layers.keyDown(with:key(30,[.command,.shift]))
        try checkLayers([g,b,r],r)
        selectLayer(300)
        try checkLayers([g,b,r],r)
        precondition(layers.layerMenu(for:layers.selection!).items.map(\.isEnabled) == [false,false,true,true])
        layers.keyDown(with:key(30,.command)) // already at the front
        layers.undoMark()
        try checkLayers([r,g,b],r)
        layers.redoMark()
        try checkLayers([g,b,r],r)
        precondition(layers.performKeyEquivalent(with:key(33,[.command,.shift])))
        try checkLayers([r,g,b],r)
        selectLayer(300)
        layers.keyDown(with:key(33,.command))
        try checkLayers([r,b,g],b)
        layers.undoMark()
        selectLayer(120)
        menu.performActionForItem(at:LayerOrder.front.rawValue)
        try checkLayers([g,b,r],r)
        layers.removeFromSuperview()

        // Compare against the same pixels before and after the first light.
        // The preview includes the in-progress drag, whereas result() must
        // only include committed marks.
        let lights = MarkCanvas(image)
        lights.styleStore = store
        overlay.contentView?.addSubview(lights)
        func lightPreview() -> NSBitmapImageRep {
            lights.needsDisplay = true
            let bitmap = lights.bitmapImageRepForCachingDisplay(in:lights.bounds)!
            lights.cacheDisplay(in:lights.bounds,to:bitmap)
            return bitmap
        }
        func lightExport() throws -> NSBitmapImageRep { NSBitmapImageRep(cgImage:try lights.result()) }
        let plain = try lightExport()
        let plainView = lightPreview()
        lights.tool = .spotlight
        lights.mouseDown(with:event(.leftMouseDown,80,105))
        lights.mouseUp(with:event(.leftMouseUp,255,295))
        let first = lights.marks[0]
        let single = try lightExport()
        let singleView = lightPreview()
        lights.mouseDown(with:event(.leftMouseDown,375,135))
        lights.mouseDragged(with:event(.leftMouseDragged,475,265))
        let twoView = lightPreview()
        precondition(pixel(twoView,110) == pixel(plainView,110))
        precondition(pixel(twoView,425) == pixel(plainView,425))
        precondition(pixel(twoView,550) == pixel(singleView,550))
        lights.mouseUp(with:event(.leftMouseUp,475,265))
        let separate = try lightExport()
        precondition(pixel(separate,110) == pixel(single,110) && pixel(separate,425) == pixel(plain,425))
        precondition(pixel(separate,550) == pixel(single,550) && pixel(separate,550) != pixel(plain,550))

        // Move the second opening over the first, then rotate it 45°.
        lights.mouseDown(with:event(.leftMouseDown,425,200))
        lights.mouseUp(with:event(.leftMouseUp,235,200))
        let crossed = try lightExport()
        for x in [110,215,270] { precondition(pixel(crossed,x) == pixel(plain,x)) }
        precondition(pixel(crossed,425) == pixel(single,425))
        lights.mouseDown(with:event(.leftMouseDown,295,275))
        lights.mouseUp(with:event(.leftMouseUp,225,290,.shift))
        precondition(abs(lights.marks[1].rotation - .pi/4) < 0.001 && lights.marks[0].rect == first.rect)
        let turned = try lightExport()
        for x in [110,215,295] { precondition(pixel(turned,x) == pixel(plain,x)) }
        // Core Graphics can round a rotated mask one 8-bit step differently
        // from an axis-aligned mask on Intel. Keep the unshaded checks exact.
        func outerShade(_ bitmap: NSBitmapImageRep) -> [Int] {
            let c = pixel(bitmap,550).usingColorSpace(.sRGB)!
            return [c.redComponent,c.greenComponent,c.blueComponent,c.alphaComponent].map { Int(($0 * 255).rounded()) }
        }
        let actual = outerShade(turned), expected = outerShade(single)
        precondition(zip(actual,expected).allSatisfy { abs($0 - $1) <= 1 },
                     "Outer spotlight shade \(actual) differs from \(expected)")
        var dim = lights.marks[1].style
        dim.strength = 10
        lights.applyStyle(dim,persist:false)
        let changed = try lightExport()
        precondition(lights.marks.allSatisfy { $0.style.strength == 10 })
        precondition(pixel(changed,550) != pixel(turned,550) && pixel(changed,215) == pixel(plain,215))
        lights.undoMark()
        let reverted = try lightExport()
        precondition(pixel(reverted,550) == pixel(turned,550))
        lights.redoMark()
        lights.append(lights.marks[1]) // identical outlines must not cancel each other
        let duplicate = try lightExport()
        for x in [110,215,295,550] { precondition(pixel(duplicate,x) == pixel(changed,x)) }
        lights.tool = .select
        lights.mouseDown(with:event(.leftMouseDown,255,200))
        lights.mouseUp(with:event(.leftMouseUp,255,200))
        precondition(lights.selection == 0)
        lights.removeFromSuperview()
        print("Spotlight preview, disjoint, overlapping, rotated and duplicate openings, shared strength and undo passed.")

        canvas.tool = .select
        store.set(true,forKey:"SmartGuides")
        for x in [40,170,380] {
            var m = Mark(tool:.rectangle,points:[CGPoint(x:x,y:100),CGPoint(x:x+70,y:170)],color:.red,width:2)
            m.style.fill = .red
            canvas.append(m)
        }
        drag(75,135,133,135,.option)
        precondition(canvas.marks.count == 4 && canvas.marks[3].rect.maxX == 170)
        canvas.undoMark()
        precondition(canvas.marks.count == 3)
        click(75,135)
        canvas.copyStyle()
        click(200,135)
        canvas.pasteStyle()
        canvas.keyDown(with:key(0,.command))
        canvas.align(6)
        precondition(canvas.marks[1].rect.minX == 210)
        canvas.align(0)
        precondition(canvas.marks.allSatisfy { $0.rect.minX == 40 })
        canvas.toggleLock(all:false)
        canvas.keyDown(with:key(0,.command))
        precondition(canvas.selectedIndices.isEmpty)
        canvas.toggleLock(all:true)
        precondition(canvas.marks.allSatisfy { !$0.locked })
        let initialPixels = try pixels()
        for zoom in [0.1,1.0,2.0,5.0,20.0] {
            canvas.changeZoom(zoom)
            let output = try pixels()
            precondition(output == initialPixels && (1...12).contains(canvas.zoom))
        }
        canvas.changeZoom(1)
        canvas.loadMarks([])
        store.set(false,forKey:"SmartGuides")
        print("Option-drag, snapping, alignment, spacing, locking and zoom/export independence passed.")

        // Group gestures and layer commands run on the real canvas. Fixed
        // overlays and the capture frame must survive every bulk action.
        canvas.tool = .select
        canvas.append(Mark(tool:.regionRectangle,points:[CGPoint(x:10,y:15),CGPoint(x:620,y:380)],color:.cyan,width:1))
        func tile(_ x: Int, _ fill: NSColor) -> Mark {
            var item = Mark(tool:.rectangle,points:[CGPoint(x:x,y:135),CGPoint(x:x+95,y:205)],color:.white,width:3)
            item.style.fill = fill
            item.style.radius = 9
            return item
        }
        canvas.append(tile(80,.systemOrange))
        canvas.append(tile(220,.systemBlue))
        canvas.append(tile(360,.systemGreen))
        let fixedRegion = canvas.selectedRegion
        let noControls = try pixels()
        click(115,165)
        drag(260,165,260,165,.shift)
        precondition(canvas.selectedIndices == [1,2])
        let withControls = try pixels()
        precondition(noControls == withControls)
        drag(115,165,145,190)
        precondition(canvas.marks[1].rect.minX == 110 && canvas.marks[2].rect.minY == 160)
        canvas.undoMark()
        precondition(canvas.marks[1].rect.minX == 80 && canvas.selectedIndices == [1,2])
        drag(115,165,0,165)
        precondition(canvas.marks[1].rect.minX == 0 && canvas.marks[2].rect.minX == 140)
        canvas.undoMark()
        drag(315,205,362,219)
        precondition(abs(canvas.marks[1].rect.width-114) < 0.01 && canvas.marks[1].rect.minX == 80)
        precondition(abs(canvas.marks[2].rect.height-84) < 0.01)
        canvas.undoMark()
        drag(325,215,205,300)
        precondition(canvas.marks[1].rotation > 0.9 && canvas.marks[1].rotation == canvas.marks[2].rotation)
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"] {
            let box = CGRect(x:38,y:23,width:475,height:302)
            if let bitmap = canvas.bitmapImageRepForCachingDisplay(in:box) {
                canvas.cacheDisplay(in:box,to:bitmap)
                try bitmap.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+".group.png"))
            }
        }
        let turnedGroup = canvas.groupFrame!
        let fixedStart = turnedGroup.rect.origin.applying(turnedGroup.transform)
        let handleStart = CGPoint(x:turnedGroup.rect.maxX,y:turnedGroup.rect.maxY).applying(turnedGroup.transform)
        drag(handleStart.x,handleStart.y,handleStart.x+12,handleStart.y+25)
        let changedGroup = canvas.groupFrame!
        let fixedEnd = changedGroup.rect.origin.applying(changedGroup.transform)
        precondition(changedGroup.rect.width > turnedGroup.rect.width && hypot(fixedStart.x-fixedEnd.x,fixedStart.y-fixedEnd.y)<0.1)
        canvas.undoMark()
        precondition(canvas.groupFrame?.rotation == turnedGroup.rotation)
        canvas.undoMark()
        canvas.keyDown(with:key(30,[.command,.shift]))
        precondition(canvas.selectedIndices == [2,3] && canvas.marks[2].rect.minX == 80)
        canvas.keyDown(with:key(2,.command))
        precondition(canvas.selectedIndices == [4,5] && canvas.marks[4].rect.minX == 92)
        canvas.keyDown(with:key(51))
        precondition(canvas.marks.count == 4 && canvas.selectedIndices.isEmpty)
        canvas.undoMark()
        precondition(canvas.selectedIndices == [4,5])
        canvas.redoMark()
        drag(60,120,340,230,.shift)
        precondition(canvas.selectedIndices == [2,3])
        drag(260,165,260,165,.shift)
        precondition(canvas.selection == 2)
        canvas.keyDown(with:key(0,.command))
        precondition(canvas.selectedIndices == [1,2,3])
        canvas.keyDown(with:key(124,.shift))
        precondition(canvas.marks[2].rect.minX == 90 && canvas.marks[3].rect.minX == 230)
        canvas.keyDown(with:key(51))
        precondition(canvas.marks.count == 1 && canvas.selectedRegion == fixedRegion)
        for _ in 0..<MARK_HISTORY where !canvas.marks.isEmpty { canvas.undoMark() }
        precondition(canvas.marks.isEmpty)
        print("Group selection, marquee, resize, rotation, duplication, layer order and undo passed.")
        canvas.tool = .regionEllipse
        drag(40,40,560,340)
        let ellipse = try pixels()
        precondition(ellipse[3] == 0 && ellipse.count == 520*300*4)
        canvas.undoMark()
        canvas.tool = .regionFreehand
        canvas.mouseDown(with:event(.leftMouseDown,40,40))
        canvas.mouseDragged(with:event(.leftMouseDragged,500,40))
        canvas.mouseUp(with:event(.leftMouseUp,280,320))
        let triangle = try pixels()
        precondition(triangle[3] == 0 && triangle.count == 460*280*4)
        canvas.undoMark()
        canvas.tool = .regionRectangle
        canvas.targets = [CGRect(x:40,y:40,width:520,height:300)]
        canvas.mouseMoved(with:event(.mouseMoved,100,100))
        click(100,100)
        precondition(canvas.selectedRegion == canvas.targets.first)
        canvas.keyDown(with:key(124))
        precondition(canvas.selectedRegion?.minX == 41)
        canvas.keyDown(with:key(123,.control))
        precondition(canvas.selectedRegion?.width == 521)
        canvas.keyDown(with:key(123,.shift))
        precondition(canvas.selectedRegion == canvas.targets.first)
        canvas.undoMark()
        canvas.redoMark()
        canvas.frameRatio = 3
        drag(560,340,520,320)
        let box = canvas.selectedRegion!
        precondition(box.width * 9 == box.height * 16)
        canvas.undoMark()
        canvas.frameRatio = 0
        let baseline = try pixels()
        let last = canvas.selectedRegion
        canvas.previousRegion = last
        let size = CGSize(width: 3840,height: 2160)
        precondition(CaptureFiles.outputSize(size,percent:200) == CGSize(width:7680,height:4320))
        precondition(CaptureFiles.outputSize(size,percent:300) == nil)
        precondition(CaptureFiles.outputSize(CGSize(width: 3, height: 7), percent: 150) == CGSize(width: 5, height: 11))
        precondition(syUseJpeg(2, 2048000, 2048) == 0 && syUseJpeg(2, 2048001, 2048) == 1)
        let restore = MarkCanvas(image)
        restore.previousRegion = last
        restore.tool = .regionRectangle
        restore.keyDown(with:key(15))
        precondition(restore.selectedRegion == last)
        restore.exportScale = 800
        precondition(restore.canExport)
        let quick = MarkCanvas(image)
        quick.quick = true
        quick.isCapture = true
        quick.tool = .regionRectangle
        var published = 0
        quick.finish = { published += 1 }
        quick.mouseDown(with:event(.leftMouseDown,30,40))
        quick.mouseUp(with:event(.leftMouseUp,110,160))
        precondition(published == 1)
        quick.undoMark()
        quick.keyDown(with:key(49))
        quick.mouseDown(with:event(.leftMouseDown,30,40))
        quick.mouseUp(with:event(.leftMouseUp,110,160))
        precondition(published == 1 && quick.hasCrop)
        for tool in Tool.ordered where !tool.crops && tool != .select {
            canvas.tool = tool
            if tool.styled {
                precondition(!panel().isHidden && canvas.bounds.contains(panel().frame), "Inspector for \(tool)")
            }
            switch tool {
            case .text,.speech:
                click(120,230)
                let input = canvas.subviews.compactMap { $0 as? CaptionInput }.first!
                precondition(!canvas.performKeyEquivalent(with:key(30,.command)))
                input.insertText("Abc",replacementRange:NSRange(location:NSNotFound,length:0))
                input.keyDown(with:key(36))
            case .step,.emoji,.cursor: click(140,170)
            case .image:
                canvas.place(NSImage(cgImage:image,size:CGSize(width:60,height:60)),at:CGPoint(x:600,y:12))
                precondition(canvas.selectedRegion!.contains(canvas.marks.last!.rect))
            case .clone:
                click(400,230)
                drag(100,100,230,220)
            default: drag(90,90,280,230)
            }
            precondition(canvas.marks.count == 2 && canvas.marks.last?.tool == tool, "\(tool) insertion failed")
            if tool == .arrow || tool == .line {
                for endpoint in canvas.marks.last!.points {
                    canvas.mouseMoved(with:event(.mouseMoved,endpoint.x,endpoint.y))
                    precondition(NSCursor.current === ResizeCursor.at(atan2(140,190)))
                }
            }
            let marked = try pixels()
            precondition(marked != baseline, "\(tool) had no visible effect")
            canvas.undoMark()
            let clean = try pixels()
            precondition(clean == baseline, "\(tool) undo failed")
            canvas.redoMark()
            let restored = try pixels()
            precondition(restored == marked, "\(tool) redo failed")
            canvas.undoMark()
        }

        canvas.tool = .arrow
        drag(90,90,270,230)
        canvas.tool = .select
        click(105,215)
        precondition(canvas.selection == nil)
        click(180,160)
        precondition(canvas.selection == 1)
        drag(270,230,310,170)
        precondition(canvas.marks[1].points[1] == CGPoint(x:310,y:170))
        canvas.keyDown(with:key(2,.command))
        precondition(canvas.selection == 2 && canvas.marks.count == 3)
        canvas.keyDown(with:key(117))
        precondition(canvas.marks.count == 2)
        canvas.undoMark()
        precondition(canvas.marks.count == 3)
        canvas.redoMark()
        canvas.tool = .rectangle
        drag(110,110,220,210)
        drag(220,210,260,230)
        precondition(canvas.marks.last!.rect.size == CGSize(width:150,height:120))
        choose("Стиль линии")
        choose("Штрихи")
        choose("Скругление углов")
        choose("12 px")
        choose("Заливка")
        let field = panel().subviews.compactMap { $0 as? NSTextField }.first(where: \.isEditable)!
        field.stringValue = "#ABCDEF80"
        panel().controlTextDidChange(Notification(name:NSControl.textDidChangeNotification,object:field))
        precondition(canvas.marks.last?.style.fill.markHex == "#ABCDEF80")
        _ = panel().dismiss()
        precondition(canvas.marks.last!.style.fill.markHex == "#ABCDEF80")
        var saved = MarkStyle()
        saved.restore(for:.rectangle,from:store)
        precondition(saved.dash == 1 && saved.radius == 12 && saved.fill.markHex == "#ABCDEF80")
        precondition(NSColor.markColor("#abc")?.markHex == "#AABBCCFF" && NSColor.markColor("oops") == nil)
        choose("Цвет")
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"],
           let bitmap = panel().bitmapImageRepForCachingDisplay(in: panel().bounds) {
            panel().cacheDisplay(in: panel().bounds, to: bitmap)
            try bitmap.representation(using: .png, properties: [:])?.write(to: URL(fileURLWithPath: path + ".palette.png"))
        }
        let picker = panel().subviews.compactMap { $0 as? MarkColorPicker }.first!
        let sample = picker.convert(CGPoint(x:104, y:170),to:nil)
        let priorColor = canvas.marks.last!.style.ink
        picker.mouseDown(with:event(.leftMouseDown,sample.x,sample.y))
        precondition(canvas.marks.last!.style.ink != priorColor)
        picker.mouseDragged(with:event(.leftMouseDragged,sample.x+13,sample.y-11))
        picker.mouseDragged(with:event(.leftMouseDragged,sample.x+22,sample.y-18))
        picker.mouseUp(with:event(.leftMouseUp,sample.x+22,sample.y-18))
        let hex = panel().subviews.compactMap { $0 as? NSTextField }.first(where: \.isEditable)!.stringValue
        precondition(canvas.marks.last?.style.ink.markHex == hex)
        canvas.undoMark()
        precondition(canvas.marks.last!.style.ink == priorColor)
        canvas.redoMark()
        precondition(canvas.marks.last?.style.ink.markHex == hex)
        canvas.tool = .select
        click(140,140)
        choose("Цвет")
        canvas.keyDown(with:key(53))
        precondition(panel().subviews.allSatisfy { !($0 is MarkColorPicker) })
        choose("Цвет")
        choose("Взять цвет со снимка")
        click(150,150)
        precondition(canvas.marks.last?.style.ink.markHex == "#FFFFFFFF")
        canvas.tool = .blur
        choose("Сила эффекта")
        choose("25")
        drag(300,140,410,210)
        precondition(canvas.marks.last?.style.strength == 25)
        canvas.tool = .step
        click(320,260)
        click(400,260)
        canvas.tool = .select
        click(320,260)
        canvas.keyDown(with:key(51))
        canvas.tool = .step
        click(490,260)
        precondition(canvas.marks.last?.text == "3")
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"] {
            let output = NSBitmapImageRep(cgImage:try canvas.result())
            try output.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+".result.png"))
        }
        canvas.tool = .cursor
        click(270,200)
        let tip = CGPoint(x:270,y:200)
        for stamp in CursorStamp.allCases {
            choose("Вид указателя")
            choose(stamp.title)
            let cursor = canvas.marks.last!
            let hotspot = cursor.style.cursor.hotSpot(in:cursor.rect)
            precondition(cursor.style.cursor == stamp && hypot(hotspot.x-tip.x,hotspot.y-tip.y) <= 1.2)
        }
        canvas.tool = .rectangle
        drag(300,90,440,160)
        let beforeRotation = try pixels()
        let object = canvas.marks.last!
        func checkGrips(_ mark: Mark) {
            let box = mark.rect
            for scale: CGFloat in [0.5, 1, 2] {
                for x: CGFloat in [-1, 1] {
                    for y: CGFloat in [-1, 1] {
                        func grip(_ d: CGFloat) -> Int? {
                            let p = CGPoint(x:box.midX + x*(box.width/2 + d/scale),
                                            y:box.midY + y*(box.height/2 + d/scale))
                            return mark.objectGrip(at:p.applying(mark.transform),scale:scale)
                        }
                        precondition(grip(0) != nil && grip(0) != Mark.rotateGrip)
                        precondition(grip(9) == Mark.rotateGrip && grip(-8) == nil && grip(21) == nil)
                    }
                }
            }
        }
        checkGrips(object)
        let handle = CGPoint(x:object.rect.maxX+10,y:object.rect.maxY+10)
        canvas.mouseMoved(with:event(.mouseMoved,handle.x,handle.y))
        precondition(NSCursor.current === RotationCursor.at(object.cornerAngle(at:handle)))
        canvas.mouseDown(with:event(.leftMouseDown,handle.x,handle.y))
        canvas.mouseDragged(with:event(.leftMouseDragged,429,91,.shift))
        let angle = canvas.marks.last!.rotation
        precondition(abs(angle + .pi/3) < 0.001)
        if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"] {
            let rect = CGRect(x:230,y:0,width:300,height:255)
            if let bitmap = canvas.bitmapImageRepForCachingDisplay(in:rect) {
                canvas.cacheDisplay(in:rect,to:bitmap)
                try bitmap.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+".turn.png"))
            }
        }
        canvas.mouseUp(with:event(.leftMouseUp,429,91,.shift))
        let afterRotation = try pixels()
        precondition(afterRotation != beforeRotation)
        canvas.undoMark()
        let undoneRotation = try pixels()
        precondition(undoneRotation == beforeRotation)
        canvas.redoMark()
        let rotated = canvas.marks.last!
        checkGrips(rotated)
        for (point, grip) in rotated.handles {
            let p = point.applying(rotated.transform)
            canvas.mouseMoved(with:event(.mouseMoved,p.x,p.y))
            let expected: CGFloat
            switch grip {
            case GRIP_TOP, GRIP_BOTTOM: expected = .pi/2
            case GRIP_LEFT, GRIP_RIGHT: expected = 0
            case GRIP_TOP | GRIP_RIGHT, GRIP_BOTTOM | GRIP_LEFT: expected = .pi/4
            default: expected = -.pi/4
            }
            precondition(NSCursor.current === ResizeCursor.at(expected + angle))
        }
        // The unrotated crop must not inherit the object's angle.
        if let box = canvas.selectedRegion {
            canvas.mouseMoved(with:event(.mouseMoved,box.minX,box.midY))
            precondition(NSCursor.current === ResizeCursor.at(0))
        }
        let fixedCorner = rotated.rect.origin.applying(rotated.transform)
        let corner = CGPoint(x:rotated.rect.maxX,y:rotated.rect.maxY).applying(rotated.transform)
        drag(corner.x,corner.y,corner.x+20,corner.y+16)
        let resized = canvas.marks.last!
        let fixed = resized.rect.origin.applying(resized.transform)
        precondition(abs(resized.rotation-angle)<0.001 && hypot(fixed.x-fixedCorner.x,fixed.y-fixedCorner.y)<1)
        precondition(resized.rect.size != rotated.rect.size)
        canvas.tool = .select
        let point = CGPoint(x:resized.rect.maxX-15,y:resized.rect.midY).applying(resized.transform)
        drag(point.x,point.y,point.x+12,point.y+7)
        precondition(canvas.selection == canvas.marks.count-1)
        precondition(abs(canvas.marks.last!.rect.midX-resized.rect.midX-12)<1)
        let moved = canvas.marks.last!
        let reset = CGPoint(x:moved.rect.minX-9,y:moved.rect.minY-9).applying(moved.transform)
        canvas.mouseDown(with:event(.leftMouseDown,reset.x,reset.y,clicks:2))
        canvas.mouseUp(with:event(.leftMouseUp,reset.x,reset.y,clicks:2))
        precondition(canvas.marks.last!.rotation == 0)
        canvas.undoMark()
        precondition(canvas.marks.last!.rotation == angle)
        overlay.canvas.keyDown(with:key(28,.option))
        precondition(overlay.bar.densityLabel == "1:1" && overlay.canvas.exportScale == 100)
        overlay.canvas.keyDown(with:key(48))
        overlay.canvas.keyDown(with:key(48, .shift))
        overlay.canvas.keyDown(with:key(48))
        overlay.canvas.keyDown(with:key(49))
        precondition(overlay.canvas.tool == .regionRectangle)
        print("Layer shortcuts, menu, export, undo and directional resize cursors passed.")
        print("22 tools passed. Export pixels, undo/redo, geometry, properties, saved styles and keyboard checked.")
    }
}
