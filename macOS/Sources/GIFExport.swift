import AVFoundation
import ImageIO
import UniformTypeIdentifiers

enum GIFExport {
    static func indexed(_ frame: CGImage, colors: Int) throws -> CGImage {
        let width = frame.width, height = frame.height
        guard width > 0, height > 0, width <= 128_000_000 / height,
              videoAllowed(Int32(VID_GIF_COLORS), Int32(clamping: colors)) != 0 else {
            throw CocoaError(.fileWriteUnknown)
        }
        let pixels = width * height
        let rgb = CGColorSpaceCreateDeviceRGB()
        let flags = CGImageAlphaInfo.premultipliedLast.rawValue | CGBitmapInfo.byteOrder32Big.rawValue
        guard let context = CGContext(data:nil, width:width, height:height, bitsPerComponent:8,
                                      bytesPerRow:width * 4, space:rgb, bitmapInfo:flags) else {
            throw CocoaError(.fileWriteUnknown)
        }
        context.draw(frame, in:CGRect(x:0, y:0, width:width, height:height))
        guard let rgba = context.data else { throw CocoaError(.fileWriteUnknown) }
        var indices = [UInt8](repeating:0, count:pixels)
        var palette = [UInt8](repeating:0, count:colors * 3)
        let count = withExtendedLifetime(context) {
            syGifPalette(rgba.assumingMemoryBound(to:UInt8.self), pixels, Int32(colors), &indices, &palette)
        }
        guard count > 0,
              let space = CGColorSpace(indexedBaseSpace:rgb, last:max(1,Int(count) - 1), colorTable:palette),
              let data = CGDataProvider(data:Data(indices) as CFData),
              let result = CGImage(width:width, height:height, bitsPerComponent:8, bitsPerPixel:8,
                                   bytesPerRow:width, space:space, bitmapInfo:CGBitmapInfo(rawValue:0),
                                   provider:data, decode:nil, shouldInterpolate:false, intent:.defaultIntent)
        else { throw CocoaError(.fileWriteUnknown) }
        return result
    }

    // Keep the H.264 file until the GIF has been finalized and published.
    @discardableResult
    static func convert(_ movie: URL, to target: URL, fps: Int, colors: Int = 256,
                        progress: @Sendable (Int) async -> Void = { _ in }) async throws -> URL {
        let asset = AVURLAsset(url: movie)
        let duration = try await asset.load(.duration).seconds
        guard duration.isFinite, duration > 0, fps > 0 else { throw CocoaError(.fileReadCorruptFile) }
        let count = Int(ceil(duration * Double(fps)))
        let generator = AVAssetImageGenerator(asset: asset)
        generator.appliesPreferredTrackTransform = true
        generator.requestedTimeToleranceAfter = .zero
        let temporary = target.deletingLastPathComponent().appending(path: ".\(UUID()).gif")
        defer { try? FileManager.default.removeItem(at: temporary) }
        guard let destination = CGImageDestinationCreateWithURL(temporary as CFURL,
                UTType.gif.identifier as CFString, count, nil) else { throw CocoaError(.fileWriteUnknown) }
        let loop = [kCGImagePropertyGIFDictionary: [kCGImagePropertyGIFLoopCount: 0]]
        CGImageDestinationSetProperties(destination, loop as CFDictionary)
        var lastPercent = 0
        for index in 0..<count {
            try Task.checkCancellation()
            let time = CMTime(value: Int64(index), timescale: Int32(fps))
            let frame = try await generator.image(at: time).image
            // GIF durations are integral centiseconds. Distribute rounding across frames.
            let start = (index * 100 + fps / 2) / fps
            let end = ((index + 1) * 100 + fps / 2) / fps
            let options = [kCGImagePropertyGIFDictionary: [kCGImagePropertyGIFDelayTime: Double(end - start) / 100]]
            try autoreleasepool {
                let image = try indexed(frame, colors:colors)
                CGImageDestinationAddImage(destination, image, options as CFDictionary)
            }
            let percent = min(99, (index + 1) * 100 / count)
            if percent > lastPercent {
                lastPercent = percent
                await progress(percent)
            }
        }
        guard CGImageDestinationFinalize(destination) else { throw CocoaError(.fileWriteUnknown) }
        let published = try CaptureFiles.publish(temporary, to:target)
        await progress(100)
        return published
    }
}
