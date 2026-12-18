import AppKit

enum CaptureSeries {
    // Compare rows in a narrow, full-height copy. Reject ambiguous seams on blank
    // or repeated content rather than silently dropping text.
    struct Rows: Sendable {
        let width: Int
        let height: Int
        private let samples: [UInt8]

        init?(_ image:CGImage) {
            let h = image.height
            guard (48...16384).contains(h) else { return nil }
            guard let ctx = CGContext(data:nil,width:32,height:h,bitsPerComponent:8,bytesPerRow:32,
                                      space:CGColorSpaceCreateDeviceGray(),bitmapInfo:0), let data = ctx.data else { return nil }
            ctx.interpolationQuality = .medium
            ctx.draw(image,in:CGRect(x:0,y:0,width:32,height:h))
            width = image.width
            height = h
            samples = withExtendedLifetime(ctx) {
                Array(UnsafeBufferPointer(start:data.assumingMemoryBound(to:UInt8.self),count:h*32))
            }
        }

        func overlap(with next: Rows) -> Int? {
            guard width == next.width, height == next.height else { return nil }
            let match = Int(syOverlapRows(samples,next.samples,Int32(height)))
            return match > 0 ? match : nil
        }
    }

    static func overlap(_ a: CGImage, _ b: CGImage) -> Int? {
        guard let first = Rows(a), let next = Rows(b) else { return nil }
        return first.overlap(with:next)
    }

    static func stack(_ images:[CGImage]) throws -> CGImage {
        let w = images.map(\.width).max() ?? 0, h = images.reduce(0) { $0+$1.height }
        guard sySeriesFits(Int32(clamping:images.count),Int32(clamping:w),Int32(clamping:h)) != 0,
              let ctx = CGContext(data:nil,width:w,height:h,bitsPerComponent:8,bytesPerRow:0,
                                  space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)
        else { throw CocoaError(.fileReadTooLarge) }
        var y = h
        for image in images {
            y -= image.height
            ctx.draw(image,in:CGRect(x:0,y:y,width:image.width,height:image.height))
        }
        guard let image = ctx.makeImage() else { throw CaptureFailure.pngEncoding }
        return image
    }

    @MainActor static func collect(screen:NSScreen,picker:RegionPicker,scrolling:Bool,
                                   grab:(CGRect) async throws -> CGImage) async throws -> CGImage? {
        var parts = [CGImage]()
        var previous:Rows?
        var region:CGRect?
        var failed = false
        while parts.count < Int(SY_SERIES_PARTS) {
            if !parts.isEmpty {
                let alert = NSAlert()
                alert.messageText = failed ? "Не удалось точно совместить фрагменты" : "Добавлено фрагментов — \(parts.count)"
                alert.informativeText = scrolling
                    ? "Прокрутите страницу вниз, оставив треть предыдущего кадра. Не включайте в область неподвижные панели."
                    : "Выберите следующую область. Снимки будут расположены друг под другом."
                alert.addButton(withTitle:scrolling ? "Снять продолжение" : "Ещё область")
                alert.addButton(withTitle:"К разметке")
                alert.addButton(withTitle:"Отмена")
                let result = alert.runModal()
                if result == .alertSecondButtonReturn { break }
                if result != .alertFirstButtonReturn { return nil }
            }
            if !scrolling || region == nil { region = await picker.selectRecording(on:screen) }
            guard let region else { return nil }
            try await Task.sleep(for:.milliseconds(120))
            let shot = try await grab(region)
            if scrolling {
                let (current,overlap) = await Task.detached(priority:.userInitiated) { [previous] in
                    let rows = Rows(shot)
                    return (rows,rows.flatMap { previous?.overlap(with:$0) })
                }.value
                if !parts.isEmpty {
                    guard let n = overlap,
                          let tail = shot.cropping(to:CGRect(x:0,y:n,width:shot.width,height:shot.height-n)) else {
                        failed = true
                        continue
                    }
                    parts.append(tail)
                } else {
                    parts.append(shot)
                }
                previous = current
            } else { parts.append(shot) }
            failed = false
            guard parts.count*shot.width*shot.height <= 64_000_000,
                  parts.reduce(0,{ $0+$1.width*$1.height }) <= 48_000_000 else { throw CocoaError(.fileReadTooLarge) }
        }
        let images = parts
        return try await Task.detached { try stack(images) }.value
    }
}
