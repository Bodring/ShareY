import AppKit

// Compile the app sources with -O -whole-module-optimization -D LAUNCH_CHECKS.
// No live screen, default clipboard, personal archive or network is used here.
@main @MainActor
enum PerformanceChecks {
    static func time(_ name: String, _ iterations: Int = 1, _ operation: () throws -> Int) rethrows {
        var times = [Double]()
        var result = 0
        for sample in 0...9 {
            let start = DispatchTime.now().uptimeNanoseconds
            for _ in 0..<iterations {
                result &+= try autoreleasepool(invoking: operation)
            }
            let elapsed = Double(DispatchTime.now().uptimeNanoseconds - start) / 1e6
            if sample > 0 { times.append(elapsed / Double(iterations)) }
        }
        print("\(name),\(times.sorted()[4]),\(result)")
    }

    static func main() throws {
        if CommandLine.arguments.dropFirst().first == "--read-test-board" {
            try readBoard()
            return
        }
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        Task { @MainActor in
            do { try await runChecks() }
            catch { print(error); exit(1) }
            app.terminate(nil)
        }
        app.run()
    }

    // A second process actually asks AppKit for the PNG, just as a paste
    // would. Compare every byte against the two alternating reference images.
    static func readBoard() throws {
        let name = NSPasteboard.Name(CommandLine.arguments[2])
        precondition(name != .general)
        let board = NSPasteboard(name: name)
        let samples = try CommandLine.arguments.dropFirst(3).map { try Data(contentsOf: URL(filePath: $0)) }
        while readLine() != nil {
            autoreleasepool {
                let bytes = board.data(forType: .png)
                let end = DispatchTime.now().uptimeNanoseconds
                let index = samples.firstIndex(where: { $0 == bytes }) ?? -1
                FileHandle.standardOutput.write(Data("\(end) \(index)\n".utf8))
            }
        }
    }

    static func checkPastes(_ frames: [CGImage], folder: URL, screen: NSScreen) async throws {
        let board = NSPasteboard.withUniqueName()
        defer { board.releaseGlobally() }
        let pngs = try frames.map { try CaptureFiles.encodePNG($0) }
        precondition(pngs[0] != pngs[1])
        let reader = Process(), requests = Pipe(), replies = Pipe()
        reader.executableURL = URL(filePath: CommandLine.arguments[0])
        reader.arguments = ["--read-test-board",board.name.rawValue] + (try pngs.enumerated().map { i, png in
            let url = folder.appending(path: "reference-\(i).bin")
            try png.write(to: url)
            return url.path
        })
        reader.standardInput = requests
        reader.standardOutput = replies
        try reader.run()
        defer {
            requests.fileHandleForWriting.closeFile()
            reader.waitUntilExit()
        }
        func request() { requests.fileHandleForWriting.write(Data([10])) }
        func response() async -> (UInt64, Int) {
            let file = replies.fileHandleForReading
            let data = await Task.detached { file.availableData }.value
            let fields = String(decoding: data, as: UTF8.self).split(separator: " ")
            return (UInt64(fields[0])!, Int(fields[1].trimmingCharacters(in: .newlines))!)
        }
        let clipboard = ScreenshotClipboard()
        var prefs = Preferences()
        prefs[QUICK] = 1
        prefs[FRAME_RATIO] = 0
        for legacy in [true, false] {
            var published = [Double](), ready = [Double](), previous = 0
            board.clearContents()
            precondition(board.setData(pngs[1],forType:.png))
            request()
            let initial = await response()
            precondition(initial.1 == 1)
            for i in 0...10 {
                let frame = frames[i % 2]
                let overlay = RegionEditor(image: frame,screen: screen,preferences: prefs,forceEdit:false,targets:[])
                let canvas = overlay.canvas
                canvas.frame = CGRect(x:0,y:0,width:frame.width/2,height:frame.height/2)
                func mouse(_ type: NSEvent.EventType, _ end: Bool) -> NSEvent {
                    let at = end ? CGPoint(x:canvas.bounds.width,y:canvas.bounds.height) : .zero
                    return NSEvent.mouseEvent(with:type,location:at,modifierFlags:[],timestamp:0,
                        windowNumber:overlay.windowNumber,context:nil,eventNumber:0,clickCount:1,pressure:1)!
                }
                var transfer: ScreenshotClipboard.Transfer?
                var output: CGImage?
                var announced: UInt64 = 0
                overlay.bar.select(.regionRectangle)
                overlay.bar.onAccept = {
                    let image = try! canvas.result()
                    output = image
                    if !legacy {
                        transfer = clipboard.begin(to:board) { image }
                        announced = DispatchTime.now().uptimeNanoseconds
                    }
                }
                canvas.mouseDown(with:mouse(.leftMouseDown,false))
                canvas.mouseDragged(with:mouse(.leftMouseDragged,true))
                let up = mouse(.leftMouseUp,true)
                let start = DispatchTime.now().uptimeNanoseconds
                canvas.mouseUp(with:up)
                overlay.bar.onAccept = nil
                overlay.close()
                let image = output!
                if let transfer {
                    request()
                    let result = try await clipboard.finish(transfer,timeout:nil)
                    precondition(result.copied && result.png == pngs[i % 2])
                } else {
                    // Previous export order, including the background encode.
                    let job = Task.detached(priority:.userInitiated) { try CaptureFiles.encodePNG(image) }
                    request()
                    let png = try await job.value
                    board.declareTypes([.png],owner:nil)
                    precondition(board.setData(png,forType:.png))
                    announced = DispatchTime.now().uptimeNanoseconds
                }
                let (end, index) = await response()
                precondition(index == i % 2 || (legacy && index == 1 - i % 2))
                precondition(board.data(forType:.png) == pngs[i % 2])
                if i > 0 {
                    if index != i % 2 { previous += 1 }
                    published.append(Double(announced - start)/1e6)
                    if !legacy { ready.append(Double(end - start)/1e6) }
                }
            }
            let label = "\(frames[0].height)p_" + (legacy ? "legacy" : "early")
            print("clipboard_publish_\(label),\((published.sorted()[4] + published.sorted()[5])/2),previous=\(previous)/10")
            if !legacy { print("clipboard_read_\(label),\((ready.sorted()[4] + ready.sorted()[5])/2),10") }
        }
    }

    static func runChecks() async throws {
        guard let screen = NSScreen.main else { throw CaptureFailure.displayUnavailable }
        let folder = FileManager.default.temporaryDirectory.appending(path:UUID().uuidString)
        try FileManager.default.createDirectory(at:folder,withIntermediateDirectories:true)
        defer { try? FileManager.default.removeItem(at:folder) }
        let requested = folder.appending(path:"Test.png")
        for n in 1...400 {
            try Data().write(to: n == 1 ? requested : folder.appending(path:"Test (\(n)).png"))
        }
        let files = (0..<10000).map { i in
            Archive.Entry(url:folder.appending(path:"Test-\(i).\(i % 3 == 0 ? "gif" : "png")"),date:.distantPast)
        }
        let query = Archive.Filter(query:"test 3",kind:1,members:nil,days:0,ocr:true)
        var prefs = Preferences()
        prefs[QUICK] = 1
        let ctx = CGContext(data:nil,width:3840,height:2160,bitsPerComponent:8,bytesPerRow:0,
                            space:CGColorSpace(name: CGColorSpace.sRGB)!,
                            bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
        for i in 0..<120 {
            ctx.setFillColor(CGColor(red:CGFloat(i%6)/6,green:CGFloat(i%7)/7,blue:CGFloat(i%13)/13,alpha:1))
            ctx.fill(CGRect(x:0,y:i*18,width:3840,height:18))
        }
        let image = ctx.makeImage()!
        let crop = image.cropping(to:CGRect(x:0,y:0,width:1280,height:720))!
        print("case,median_ms,check")
        time("open_region_4k",3) {
            let editor = RegionEditor(image:image,screen:screen,preferences:prefs,forceEdit:false,targets:[])
            editor.close()
            return editor.bar.visibleTools.count
        }
        let canvas = MarkCanvas(image)
        canvas.append(Mark(tool:.regionRectangle,points:[CGPoint(x:300,y:300),CGPoint(x:1580,y:1020)],color:.blue,width:1))
        try time("crop_720p",50) { try canvas.result().width }
        canvas.append(Mark(tool:.arrow,points:[CGPoint(x:360,y:400),CGPoint(x:1400,y:900)],color:.red,width:5))
        try time("annotated_720p",5) { try canvas.result().width }
        canvas.append(Mark(tool:.blur,points:[CGPoint(x:420,y:390),CGPoint(x:1100,y:860)],color:.red,width:4))
        try time("repeated_blur_720p",5) { try canvas.result().width }
        let points = (0..<2000).map { CGPoint(x:$0,y:($0 * 79) % 1080) }
        let path = Mark(tool:.freehand,points:points,color:.red,width:4)
        time("path_bounds_2000",100) { Int(path.rect.width) }
        try time("encode_png_720p",2) { try CaptureFiles.encodePNG(crop).count }
        try time("encode_png_4k") { try CaptureFiles.encodePNG(image).count }
        try time("encode_png_4k_sub") { try CaptureFiles.encodePNG(image, simpleFilter:true).count }
        let reference = try CaptureFiles.encodePNG(image)
        let filtered = try CaptureFiles.encodePNG(image, simpleFilter:true)
        func decodedPixels(_ data:Data) -> Data {
            let source = CGImageSourceCreateWithData(data as CFData,nil)!
            let decoded = CGImageSourceCreateImageAtIndex(source,0,nil)!
            precondition(decoded.width == image.width && decoded.height == image.height)
            return decoded.dataProvider!.data! as Data
        }
        precondition(decodedPixels(reference) == decodedPixels(filtered))
        try time("gif_palette_720p",2) { try GIFExport.indexed(crop, colors:128).width }
        var reuse: CGContext?
        try time("gif_palette_reused_720p",2) { try GIFExport.indexed(crop,colors:128,reusing:&reuse).width }
        let prior = reuse
        let next = try GIFExport.indexed(crop,colors:128,reusing:&reuse)
        let single = try GIFExport.indexed(crop,colors:128)
        precondition(reuse === prior && next.dataProvider!.data! as Data == single.dataProvider!.data! as Data)
        time("archive_filter_10000") { files.lazy.filter(query.needsOCR).count }
        let candidates = files.indices.filter { query.needsOCR(files[$0]) }
        var searches = [Double]()
        for sample in 0...9 {
            let start = DispatchTime.now().uptimeNanoseconds
            let plan = try await query.plan(files)
            let elapsed = Double(DispatchTime.now().uptimeNanoseconds - start) / 1e6
            precondition(plan.candidates == candidates)
            if sample > 0 { searches.append(elapsed) }
        }
        print("archive_search_plan_10000,\(searches.sorted()[4]),\(candidates.count)")
        time("filename_400_collisions") { CaptureFiles.availableURL(requested).lastPathComponent.count }
        time("preferences_10000") {
            var count = 0
            for i in 0..<10000 { count += prefs[Preferences.captureKeys[i % Preferences.captureKeys.count]] }
            return count
        }
        var scans = [Double]()
        for n in 0...9 {
            let start = DispatchTime.now().uptimeNanoseconds
            let entries = try await Archive.scan([folder])
            precondition(entries.count == 400)
            if n > 0 { scans.append(Double(DispatchTime.now().uptimeNanoseconds - start) / 1e6) }
        }
        print("archive_scan_400,\(scans.sorted()[4]),400")
        ctx.setFillColor(CGColor(gray:1,alpha:1))
        ctx.fill(CGRect(x:0,y:0,width:200,height:2160))
        let alternate = ctx.makeImage()!
        for size in [(1280,720),(1920,1080),(3840,2160)] {
            let rect = CGRect(x:0,y:0,width:size.0,height:size.1)
            try await checkPastes([image.cropping(to:rect)!,alternate.cropping(to:rect)!],folder:folder,screen:screen)
        }
    }
}
