import CoreGraphics
import CoreText
import Foundation
import ImageIO

@main
enum CaptureChecks {
    static func main() async throws {
        let bounds = CGRect(x: 0, y: 0, width: 1512, height: 982)
        let reversed = CaptureGeometry.region(from: CGPoint(x: 860, y: 420),
                                              to: CGPoint(x: 80, y: 24), in: bounds)
        precondition(reversed == CGRect(x: 80, y: 24, width: 780, height: 396))
        let clamped = CaptureGeometry.region(from: CGPoint(x: 100, y: 20),
                                             to: CGPoint(x: -40, y: 1200), in: bounds)
        precondition(clamped == CGRect(x: 0, y: 20, width: 100, height: 962))
        precondition(syScreenSurfaceBytes(3840, 2160, 8) == 66_355_200)
        precondition(syScreenSurfaceBytes(8192, 8193, 8) == 0)
        precondition(syScreenFrameBytes(3840, 2160) == 33_177_600)
        precondition(syScreenFrameBytes(8192, 8192) == 268_435_456)
        precondition(syScreenFrameBytes(8193, 8192) == 0)
        precondition(CaptureGeometry.pixelSize(for: reversed.size, scale: 1) == reversed.size)
        precondition(CaptureGeometry.pixelSize(for: reversed.size, scale: 2) == CGSize(width: 1560, height: 792))

        // A drag across the origin is clipped against each display in points
        // before conversion to its own device pixels. No implicit stitching.
        let left = CGRect(x: -1440, y: -100, width: 1440, height: 900)
        let a = CGPoint(x: -90, y: 40), b = CGPoint(x: 110, y: 90)
        let first = CaptureGeometry.region(from: a, to: b, in: left)
        let second = CaptureGeometry.region(from: b, to: a, in: bounds)
        precondition(first.maxX == second.minX && first.width + second.width == 200)
        precondition(CaptureGeometry.pixelSize(for:first.size, scale:1) == CGSize(width:90,height:50))
        precondition(CaptureGeometry.pixelSize(for:second.size, scale:2) == CGSize(width:220,height:100))

        let temporary = URL.temporaryDirectory.appending(path: "ShareY-checks-\(UUID())")
        defer { try? FileManager.default.removeItem(at: temporary) }
        let url = try CaptureFiles.makeURL(extension: "png", in: temporary)
        let next = try CaptureFiles.makeURL(extension: "png", in: temporary)
        precondition(url != next && url.pathExtension == "png")
        let image = makeTestImage()
        var preferences = Preferences()
        try preferences.readINI("[Lite]\r\nFormat=2\r\nThreshold=1\r\nQuality=90\r\nExportScale=200\r\n")
        let jpeg = try CaptureFiles.save(image, png: nil, preferences: preferences, in: temporary)
        precondition(jpeg.pathExtension == "jpg")
        let encoded = try CaptureFiles.encodePNG(image)
        for format in [0,1,2] {
            var settings = preferences
            settings[FMT] = format
            for bytes in [nil,encoded] {
                let file = try CaptureFiles.save(image,png:bytes,preferences:settings,in:temporary)
                let source = CGImageSourceCreateWithURL(file as CFURL,nil)!
                let decoded = CGImageSourceCreateImageAtIndex(source,0,nil)!
                precondition(decoded.width == image.width && decoded.height == image.height)
                precondition(file.pathExtension == (format == 0 ? "png" : "jpg"))
                if format == 0, let bytes {
                    let saved = try Data(contentsOf:file)
                    precondition(saved == bytes)
                }
            }
        }
        let enlarged = try CaptureFiles.scaled(image, preferences: preferences, region: true)
        precondition(enlarged.width == image.width * 2)
        try preferences.readINI("[Lite]\nRadius=0\nToolbarRadius=20\nToolbarIconsContrast=0")
        precondition(preferences.corner(10) == 0 && preferences.corner(7,toolbar:true) == 20 && !preferences.toolbarContrast)
        var linked = Preferences()
        try linked.readINI(preferences.ini)
        precondition(linked.toolbarRadius == 20 && !linked.toolbarContrast)
        linked.toolbarRadius = -1
        precondition(linked.corner(7,toolbar:true) == 0)
        linked[RADIUS] = -1
        precondition(linked.corner(7,toolbar:true) == 7)
        precondition(!linked.clearClipboard && linked.clipboardSeconds == 30 && linked.clipboardTimeout == nil)
        try linked.readINI("[Lite]\nSave=0\nCopy=1\nClearClipboard=1")
        precondition(linked.clipboardTimeout == .seconds(30))
        for seconds in Preferences.clipboardIntervals {
            linked.clipboardSeconds = seconds
            var restored = Preferences()
            try restored.readINI(linked.ini)
            precondition(restored.clipboardTimeout == .seconds(seconds))
            restored[SAVE] = 1
            precondition(restored.clipboardTimeout == .seconds(seconds))
            restored[COPY] = 0
            precondition(restored.clipboardTimeout == nil)
        }
        for setting in ["ClearClipboard=2", "ClipboardSeconds=-1", "ClipboardSeconds=0", "ClipboardSeconds=31"] {
            let before = linked.ini
            do {
                try linked.readINI("[Lite]\nClearClipboard=0\n\(setting)")
                preconditionFailure("Invalid clipboard setting accepted")
            } catch { precondition(linked.ini == before) }
        }
        if CommandLine.arguments.count == 2 {
            let fixture = try String(contentsOfFile:CommandLine.arguments[1],encoding:.utf8)
            var windows = Preferences()
            try windows.readINI(fixture)
            precondition(windows.ini.replacingOccurrences(of:"\r\n",with:"\n") ==
                         fixture.replacingOccurrences(of:"\r\n",with:"\n"), "Windows export changed on Mac")
        }
        let name = "ShareY.INI." + UUID().uuidString
        let defaults = UserDefaults(suiteName:name)!
        defer { defaults.removePersistentDomain(forName:name) }
        var draft = Preferences()
        try draft.readINI("\u{FEFF}[lite]\nquality=82\nCaptureDelay=9\nShowPreview=1\nPreviewWidth=400\nFolder=/ignored")
        precondition(defaults.object(forKey:"CaptureDelay") == nil)
        draft.applyControls(to:defaults)
        precondition(defaults.integer(forKey:"CaptureDelay") == 9 && defaults.bool(forKey:"ShowPreview"))
        let portable = draft.settingsINI(defaults:defaults)
        precondition(portable.contains("PreviewWidth=400") && !portable.contains("Folder="))
        var restored = Preferences()
        try restored.readINI(portable)
        precondition(restored.ini == portable)
        for broken in ["Quality=80\nquality=70","ShowPreview=0\nPreviewWidth=299","Copy=0\nSave=0","Folder=local"] {
            do { try restored.readINI("[Lite]\n"+broken); preconditionFailure("Bad settings accepted") }
            catch { precondition(restored.ini == portable) }
        }
        let original = preferences.ini
        do {
            try preferences.readINI("[Lite]\nSave=0\nCopy=0")
            preconditionFailure("Empty output profile accepted")
        } catch { precondition(preferences.ini == original) }
        try preferences.readINI(original)
        precondition(preferences.ini == original)
        let video = RecordingOptions(gif: false, preset: 1, cursor: false)
        let gif = RecordingOptions(gif: true, preset: 1, cursor: true)
        precondition(video.fps == 30 && video.maxWidth == 1600 && gif.fps == 12 && gif.maxWidth == 800)
        let suite = "ShareY-GIF-\(UUID())"
        let settings = UserDefaults(suiteName:suite)!
        defer { settings.removePersistentDomain(forName:suite) }
        settings.set(true, forKey:"RecordSound")
        settings.set(true, forKey:"RecordMicrophone")
        for value in [64,128,256,17] {
            settings.set(value, forKey:"GIFColors")
            let options = RecordingOptions(gif:true, preset:1, cursor:false, settings:settings)
            precondition(options.colors == (value == 17 ? 128 : value))
            precondition(!options.microphone && !options.systemSound)
        }
        let hsl = syHSL(255, 0, 128)
        precondition(hsl.h == 330 && hsl.s == 100 && hsl.l == 50)
        try CaptureFiles.encodePNG(image).write(to: url, options: .atomic)
        let decoded = CGImageSourceCreateWithURL(url as CFURL, nil)
            .flatMap { CGImageSourceCreateImageAtIndex($0, 0, nil) }
        precondition(decoded?.width == image.width && decoded?.height == image.height)
        let text = try CaptureFiles.recognizeText(in: url)
        precondition(text.contains("ShareY capture test"), "Unexpected OCR result: \(text)")
        if let english = try CaptureFiles.recognitionLanguages().first(where: { $0.hasPrefix("en") }) {
            let explicitText = try CaptureFiles.recognizeText(in: url, language: english)
            precondition(explicitText.contains("ShareY capture test"))
        }
        do {
            _ = try CaptureFiles.recognizeText(in: url, language: "invalid-test-tag")
            preconditionFailure("Unexpected language accepted")
        } catch CaptureFailure.ocrLanguage {}
        print("Selection geometry, Retina scaling, PNG round trip, and Vision OCR passed.")
        let preview = try JSONEncoder().encode("preview " + Data(contentsOf: url).base64EncodedString())
        for message in [#""preview /w==""#, #""preview \/w==""#] {
            let bytes = try BrowserHost.pngMessage(Data(message.utf8),prefix:"preview ")
            precondition(bytes == Data([255]))
        }
        for message in [#""preview !""#, #""render /w==""#, #""preview /w=="false"#] {
            precondition((try? BrowserHost.pngMessage(Data(message.utf8),prefix:"preview ")) == nil)
        }
        let wire = withUnsafeBytes(of: UInt32(preview.count).littleEndian) { Data($0) } + preview
        let fixture = temporary.appending(path: "message")
        try wire.write(to: fixture)
        let browser = try await BrowserHost.receive(input: FileHandle(forReadingFrom: fixture))
        precondition(browser.width == 960 && browser.height == 200)
        let rect = try RenderRequest(rect: CGRect(x: 1, y: 5, width: 55, height: 11), scale: 150)
        precondition(rect.width == 83 && rect.height == 17)
        try checkPDF()
        for data in [Data(), Data([1,0]), Data([255,255,255,255]), wire.dropLast(10), Data([48,0,0,0])+Data(repeating:0,count:48)] {
            try data.write(to:fixture)
            let input = try FileHandle(forReadingFrom:fixture)
            defer { try? input.close() }
            do {
                _ = try await BrowserHost.receive(input:input)
                preconditionFailure("Invalid browser message accepted")
            } catch {}
        }
        print("Malformed and truncated browser messages rejected.")
        try await MediaChecks.run(in: temporary)
        if ProcessInfo.processInfo.environment["SHAREY_STRESS"] == "1" {
            try stressFiles(in:temporary,image:image)
        }
    }

    @MainActor
    static func checkPDF() throws {
        let pageArea = CGRect(x:0,y:0,width:4000,height:3000)
        precondition(RenderRequest.available(in:pageArea).map(\.percent) == [100])
        precondition(RenderRequest.available(in:CGRect(x:5,y:0,width:2000,height:1000)).last?.percent == 300)
        precondition(RenderRequest.available(in:CGRect(x:0,y:0,width:500,height:200)).last?.percent == 800)
        let data = NSMutableData()
        var box = CGRect(x:0,y:0,width:160,height:100)
        let writer = CGContext(consumer:CGDataConsumer(data:data as CFMutableData)!,mediaBox:&box,nil)!
        writer.beginPDFPage(nil)
        writer.setFillColor(CGColor(gray:0,alpha:1))
        writer.fill(CGRect(x:0,y:50,width:160,height:50))
        writer.endPDFPage()
        writer.closePDF()
        let document = CGPDFDocument(CGDataProvider(data:data as CFData)!)!
        let page = document.page(at:1)!
        for scale in [100,150,200,300,400,600,800] {
            for y in [10,120] {
                let image = try SourceRender.renderPage(page) { preview in
                    precondition(preview.width == 320 && preview.height == 200)
                    return try RenderRequest(rect:CGRect(x:10,y:y,width:100,height:60),scale:scale)
                }!
                precondition(image.width == scale && image.height == scale*60/100)
                let pixels = image.dataProvider!.data!
                let value = CFDataGetBytePtr(pixels)![image.bytesPerRow*2+8]
                precondition(y == 10 ? value < 5 : value > 250, "Wrong PDF crop at scale \(scale)")
            }
        }
        for bad in [CGRect(x: -1, y: 0, width: 2, height: 2), .infinite, .null, .zero] {
            precondition((try? RenderRequest(rect: bad, scale: 100)) == nil)
        }
        precondition((try? RenderRequest(rect: box, scale: Int.max)) == nil)
        do {
            _ = try SourceRender.renderPage(page) { _ in
                try RenderRequest(rect: CGRect(x: 310, y: 0, width: 20, height: 10), scale: 100)
            }
            preconditionFailure("Crop outside preview accepted")
        } catch {}
        let cancelled = try SourceRender.renderPage(page) { _ in nil }
        precondition(cancelled == nil)
        print("PDF preview, top and bottom crops, 7 scales and cancellation passed.")
    }

    static func stressFiles(in folder: URL, image: CGImage) throws {
        let bounds = CGRect(x:-2560,y:-1440,width:5120,height:2880)
        for i in 0..<100_000 {
            let a = CGPoint(x:(i*53)%7000-3500,y:(i*137)%4000-2000)
            let b = CGPoint(x:(i*347)%7200-3600,y:(i*421)%5000-2500)
            let selection = CaptureGeometry.region(from:a,to:b,in:bounds)
            precondition(selection == CaptureGeometry.region(from:b,to:a,in:bounds))
            precondition(selection.isEmpty || bounds.contains(selection))
        }
        print("100000 reversed and out-of-bounds selection checks passed.")
        var prefs = Preferences()
        let keys = (0..<FP_COUNT).map { Int(syFileLimit(UInt32($0))) }
        let count = keys.reduce(1,*)
        for i in 0..<count {
            var combination = i
            for (field,limit) in keys.enumerated() {
                prefs[file:field] = combination % limit
                combination /= limit
            }
            let url = try CaptureFiles.makeURL(extension:"png",in:folder,preferences:prefs,application:"../Снимок: ① * 🧑‍💻")
            precondition(url.standardizedFileURL.path.hasPrefix(folder.standardizedFileURL.path+"/"))
            precondition(!url.lastPathComponent.contains(":") && !url.lastPathComponent.contains("*"))
        }
        print("\(count) file naming combinations passed.")
        let tile = image.cropping(to:CGRect(x:0,y:0,width:120,height:95))!
        var exports = 0
        for percent in stride(from:100,through:800,by:25) {
            for filter in 0..<4 {
                prefs[EXPORT_SCALE] = percent
                prefs[EXPORT_FILTER] = filter
                try autoreleasepool {
                    let scaled = try CaptureFiles.scaled(tile,preferences:prefs,region:true)
                    precondition(scaled.width == 120*percent/100)
                    for format in 0...2 {
                        prefs[FMT] = format
                        let file = try CaptureFiles.save(scaled,png:nil,preferences:prefs,in:folder)
                        let source = CGImageSourceCreateWithURL(file as CFURL,nil)!
                        let decoded = CGImageSourceCreateImageAtIndex(source,0,nil)!
                        precondition(scaled.width == decoded.width && scaled.height == decoded.height)
                        try FileManager.default.removeItem(at:file)
                        exports += 1
                    }
                }
            }
        }
        print("\(exports) image save and decode checks passed.")
        prefs[file:FP_APP] = 0
        let unicode = String(repeating:"👨‍👩‍👦",count:60)
        let longFile = try CaptureFiles.save(tile,png:nil,preferences:prefs,in:folder,application:unicode)
        precondition(FileManager.default.fileExists(atPath:longFile.path))
        precondition(longFile.lastPathComponent.hasPrefix("👨‍👩‍👦") && longFile.lastPathComponent.utf8.count <= 255)
        print("Long Unicode filename passed.")
    }

    static func makeTestImage() -> CGImage {
        let context = CGContext(
            data: nil, width: 960, height: 200, bitsPerComponent: 8, bytesPerRow: 0,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue
        )!
        context.setFillColor(CGColor(gray: 1, alpha: 1))
        context.fill(CGRect(x: 0, y: 0, width: 960, height: 200))
        let attributes = [
            kCTFontAttributeName: CTFontCreateWithName("Helvetica" as CFString, 64, nil),
            kCTForegroundColorAttributeName: CGColor(gray: 0, alpha: 1)
        ] as CFDictionary
        let text = CFAttributedStringCreate(nil, "ShareY capture test" as CFString, attributes)!
        context.textPosition = CGPoint(x: 40, y: 78)
        CTLineDraw(CTLineCreateWithAttributedString(text), context)
        return context.makeImage()!
    }
}
