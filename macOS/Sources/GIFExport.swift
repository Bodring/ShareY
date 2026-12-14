import AVFoundation
import ImageIO
import UniformTypeIdentifiers

enum GIFExport {
    // Keep the H.264 file until the GIF has been finalized and published.
    @discardableResult
    static func convert(_ movie: URL, to target: URL, fps: Int,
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
            autoreleasepool { CGImageDestinationAddImage(destination, frame, options as CFDictionary) }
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
