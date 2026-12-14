import AppKit

enum CaptureSeries {
    // Compare rows in a narrow, full-height copy. Reject ambiguous seams on blank
    // or repeated content rather than silently dropping text.
    static func overlap(_ a: CGImage, _ b: CGImage) -> Int? {
        let h = a.height
        guard a.width == b.width,h == b.height,h >= 48,h <= 16384 else { return nil }
        func rows(_ image:CGImage) -> [UInt8]? {
            guard let ctx = CGContext(data:nil,width:32,height:h,bitsPerComponent:8,bytesPerRow:32,
                                      space:CGColorSpaceCreateDeviceGray(),bitmapInfo:0), let data = ctx.data else { return nil }
            ctx.interpolationQuality = .medium
            ctx.draw(image,in:CGRect(x:0,y:0,width:32,height:h))
            return Array(UnsafeBufferPointer(start:data.assumingMemoryBound(to:UInt8.self),count:h*32))
        }
        guard let first = rows(a), let next = rows(b) else { return nil }
        var best = 5.0, second = 5.0, match = 0
        for count in max(24,h/8)...h {
            var sum = 0
            for i in 0..<32 {
                let base = ((count-1)*i/31)*32
                for x in 1..<31 { sum += abs(Int(first[(h-count)*32+base+x])-Int(next[base+x])) }
                if sum > 4800 { break }
            }
            let score = Double(sum)/960
            if score < best { second = best; best = score; match = count }
            else { second = min(second,score) }
        }
        return match < h && best < 3 && second-best > 0.1 ? match : nil
    }

    static func stack(_ images:[CGImage]) throws -> CGImage {
        let w = images.map(\.width).max() ?? 0, h = images.reduce(0) { $0+$1.height }
        guard w > 0,h > 0,h <= 32768,w*h <= 48_000_000,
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
        var previous:CGImage?
        var region:CGRect?
        var failed = false
        while parts.count < 24 {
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
            if scrolling, let previous {
                guard let n = await Task.detached(operation:{ overlap(previous,shot) }).value,
                      let tail = shot.cropping(to:CGRect(x:0,y:n,width:shot.width,height:shot.height-n)) else {
                    failed = true
                    continue
                }
                parts.append(tail)
            } else { parts.append(shot) }
            previous = shot
            failed = false
            guard parts.count*shot.width*shot.height <= 64_000_000,
                  parts.reduce(0,{ $0+$1.width*$1.height }) <= 48_000_000 else { throw CocoaError(.fileReadTooLarge) }
        }
        let images = parts
        return try await Task.detached { try stack(images) }.value
    }
}
