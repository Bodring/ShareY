import AppKit

extension LaunchChecks {
    @MainActor static func checkFeatures(_ image:CGImage,root:URL) async throws {
        var settings = Preferences()
        let defaults = "ShareY.Tests.\(UUID())"
        let store = UserDefaults(suiteName:defaults)!
        defer { store.removePersistentDomain(forName:defaults) }
        for light in [true,false] {
            for theme in Preferences.themes {
                settings[MODE] = light ? 1 : 2
                settings.chooseTheme(theme,light:light)
                settings[ACCENT] = theme*1000
                let text = settings.appearanceFile(light:light)
                var check = Preferences()
                try check.importAppearance(text)
                precondition(check.appearanceFile(light:light) == text && check[ACCENT] == theme*1000)
                let hash = "BodyFontSHA256=" + String(repeating:"a", count:64) + "\r\n"
                try check.importAppearance(text + hash)
                let legacy = text.components(separatedBy:"PaletteSide=")[0]
                    .replacingOccurrences(of:"Appearance.v2", with:"Appearance.v1")
                var one = check
                try one.importAppearance(legacy)
                precondition(one.paletteSide == 0 && one[ACCENT] == check[ACCENT])
                for broken in [text+hash+hash,text+"BodyFontSHA256=123",text+"FillOnly=01",
                               text.replacingOccurrences(of:"Mode=",with:"Mode=+"),text+"Mode=1",text+"Path=1",text.replacingOccurrences(of:"Theme=",with:"Theme=-9999")] {
                    do { try check.importAppearance(broken); preconditionFailure("Malformed appearance accepted") }
                    catch { precondition(check.appearanceFile(light:light) == text) }
                }
            }
        }
        precondition(!SidebarLayout("-appearance,-record-gif,record-gif").visible.contains(.video))
        precondition(SidebarLayout("-appearance,-record-gif,record-gif").visible.contains(.appearance))
        let pending = root.appending(path:"retry.png")
        let dest = root.appending(path:"delivered",directoryHint:.isDirectory)
        try Data([1,2,3]).write(to:pending)
        do { try Delivery.publish(pending,in:dest); preconditionFailure("Missing folder accepted") } catch {}
        try FileManager.default.createDirectory(at:dest,withIntermediateDirectories:true)
        try Delivery.publish(pending,in:dest)
        try Delivery.publish(pending,in:dest)
        let delivered = try FileManager.default.contentsOfDirectory(atPath:dest.path)
        precondition(delivered == ["retry.png"])
        try Data([4,5,6]).write(to:pending)
        do { try Delivery.publish(pending,in:dest); preconditionFailure("Collision accepted") } catch {}
        let original = try Data(contentsOf:dest.appending(path:"retry.png"))
        precondition(original == Data([1,2,3]) && FileManager.default.fileExists(atPath:pending.path))
        for mask in 0..<8 {
            store.set(mask&1 != 0,forKey:"RecordMicrophone")
            store.set(mask&2 != 0,forKey:"RecordSound")
            store.set(mask&4 != 0,forKey:"UseHEVC")
            store.set(5,forKey:"Bitrate")
            for fps in [15,24,25,30,50,60] {
                store.set(fps,forKey:"VideoFrames")
                let mp4 = RecordingOptions(gif:false,preset:1,cursor:false,settings:store)
                precondition(mp4.fps == fps && mp4.microphone == (mask&1 != 0) && mp4.systemSound == (mask&2 != 0))
                precondition(mp4.hevc == (mask&4 != 0) && mp4.bitrate == 5)
                let gif = RecordingOptions(gif:true,preset:1,cursor:false,settings:store)
                precondition(!gif.hevc && !gif.microphone && !gif.systemSound && gif.bitrate == 0)
            }
        }
        let ctx = CGContext(data:nil,width:128,height:240,bitsPerComponent:8,bytesPerRow:0,
                            space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
        for y in 0..<240 {
            ctx.setFillColor(CGColor(gray:CGFloat((y*73+y*y*11)%251)/251,alpha:1))
            ctx.fill(CGRect(x:0,y:y,width:128,height:1))
        }
        #if arch(arm64)
        let linear = CGColorSpace(name:CGColorSpace.extendedLinearSRGB)!
        let hdr = CGContext(data:nil,width:64,height:64,bitsPerComponent:16,bytesPerRow:0,space:linear,
                            bitmapInfo:CGBitmapInfo.floatComponents.rawValue | CGBitmapInfo.byteOrder16Little.rawValue |
                                CGImageAlphaInfo.premultipliedLast.rawValue)!
        hdr.setFillColor(CGColor(colorSpace:linear,components:[1.6,0.6,0.3,1])!)
        hdr.fill(CGRect(x:0,y:0,width:64,height:64))
        let data = try CaptureFiles.encodePNG(hdr.makeImage()!)
        let decoded = CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithData(data as CFData,nil)!,0,nil)
        precondition(decoded?.bitsPerComponent == 16)
        #endif
        let pattern = ctx.makeImage()!
        let first = pattern.cropping(to:CGRect(x:0,y:0,width:128,height:160))!
        let last = pattern.cropping(to:CGRect(x:0,y:80,width:128,height:160))!
        precondition(CaptureSeries.overlap(first,last) == 80 && CaptureSeries.overlap(first,first) == nil)
        let stack = try CaptureSeries.stack([first,last])
        precondition(stack.height == 320 && stack.width == 128)
        let png = root.appending(path:"source.png")
        try CaptureFiles.encodePNG(image).write(to:png)
        let item = CaptureLedger.Item(png,application:"Test",eligible:true)!
        precondition(item.matches(png))
        let batch = root.appending(path:"batch")
        try FileManager.default.createDirectory(at:batch,withIntermediateDirectories:true)
        let count = stress ? 40 : 3
        for jpg in [true,false] {
            try await GalleryExport.convert(Array(repeating:png,count:count),folder:batch,limit:120,jpeg:jpg)
        }
        let entries = try await Archive.scan([batch])
        precondition(entries.count == 2*count && entries.allSatisfy { GalleryExport.describe($0.url).contains("120 × 80") })
        try Data([1,2]).write(to:png,options:.atomic)
        precondition(!item.matches(png))
        for _ in 0..<(stress ? 20 : 2) {
            let preview = ShotPreview(image:image,file:nil) { _ in }
            preview.close()
            precondition(preview.contentView == nil)
        }
        let small = CaptureGeometry.pixelSize(for:CGSize(width:640,height:360),scale:1)
        let retina = CaptureGeometry.pixelSize(for:CGSize(width:640,height:360),scale:2)
        precondition(retina.width == small.width*2 && retina.height == small.height*2)
        for theme in Preferences.themes {
            for light in [false,true] {
                var prefs = Preferences()
                prefs.chooseTheme(theme,light:light)
                let background = prefs.palette(0,light:light)
                let foreground = prefs.palette(1,light:light)
                precondition(background != foreground && foreground.alphaComponent == 1)
            }
        }
        let marks = Tool.ordered.filter { !$0.crops && $0 != .select }.map {
            Mark(tool:$0,points:[CGPoint(x:15,y:25),CGPoint(x:100,y:85)],color:.blue,width:2,text:"Тест")
        }
        var sticker = Mark(tool:.image,points:[CGPoint(x:30,y:35),CGPoint(x:100,y:90)],color:.white,width:3)
        sticker.picture = NSImage(cgImage:image,size:.zero)
        sticker.locked = true
        sticker.rotation = 0.4
        var label = Mark(tool:.text,points:[CGPoint(x:0,y:10),CGPoint(x:130,y:70)],color:.black,width:2,text:"Ёж 🐾")
        label.style.outline = .red
        let project = try MarkProject.encode(image,[sticker,label])
        let (_,restored) = try MarkProject.decode(project)
        precondition(restored[0].picture != nil && restored[0].locked && restored[0].rotation == 0.4)
        precondition(restored[1].text == label.text && restored[1].style.outline.markHex == label.style.outline.markHex)
        // Both fixtures were written by the Windows editor, one from a Mac original.
        let fixtures = URL(fileURLWithPath:#filePath).deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("shared/tests/projects")
        let (canvas,imported) = try MarkProject.decode(Data(contentsOf:fixtures.appendingPathComponent("windows.sharey")))
        precondition(canvas.width == 240 && canvas.height == 160 && imported.count == 2)
        precondition(imported[0].locked && imported[0].rotation == 0.4 && imported[0].picture != nil)
        precondition(imported[1].text == "Ёж 🐾!" && imported[1].style.outline.markHex == "#FF0000FF")
        var revised = imported
        revised[1].text = String(repeating:"Я",count:MARK_TEXT-1)
        let (_,again) = try MarkProject.decode(MarkProject.encode(canvas,revised))
        precondition(again[1].text == revised[1].text)
        let (_,nativeLayers) = try MarkProject.decode(Data(contentsOf:fixtures.appendingPathComponent("native.sharey")))
        precondition(nativeLayers.count == 19 && nativeLayers.last?.tool == .regionFreehand)
        precondition(nativeLayers[8].picture != nil && nativeLayers[9].source == CGPoint(x:65,y:186))
        precondition(nativeLayers[11].style.cursor == .pointing && nativeLayers[0].rotation == -0.25)
        let encoded = try MarkProject.encode(image,marks)
        for _ in 0..<(stress ? 50 : 1) {
            let (base,layers) = try MarkProject.decode(encoded)
            precondition(base.width == image.width && marks.map(\.tool) == layers.map(\.tool))
        }
        do { _ = try MarkProject.decode(encoded.prefix(100)); preconditionFailure("Truncated project accepted") } catch {}
        print("36 palette round trips, invalid INI, 48 audio/codec/FPS combinations, seams, \(count*2) batch files, file identity, previews and projects passed.")
    }
}
