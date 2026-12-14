import AVFoundation
import CoreVideo
import ImageIO

private actor ProgressCheck {
    private var current = 0
    func record(_ value: Int) { precondition(value > current && value <= 100); current = value }
    func verify() { precondition(current == 100) }
}

enum MediaChecks {
    static func run(in directory: URL) async throws {
        let movie = directory.appending(path: "sample.mp4")
        let file = directory.appending(path: "test.gif")
        let writer = try AVAssetWriter(outputURL: movie, fileType: .mp4)
        let input = AVAssetWriterInput(mediaType: .video, outputSettings: [
            AVVideoCodecKey: AVVideoCodecType.h264, AVVideoWidthKey: 128, AVVideoHeightKey: 96
        ])
        let adaptor = AVAssetWriterInputPixelBufferAdaptor(assetWriterInput: input,
            sourcePixelBufferAttributes: [kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_32BGRA,
                                          kCVPixelBufferWidthKey as String: 128, kCVPixelBufferHeightKey as String: 96])
        writer.add(input)
        guard writer.startWriting() else { throw writer.error ?? CocoaError(.fileWriteUnknown) }
        writer.startSession(atSourceTime: .zero)
        for index in 0..<6 {
            var buffer: CVPixelBuffer?
            guard let pool = adaptor.pixelBufferPool,
                  CVPixelBufferPoolCreatePixelBuffer(nil, pool, &buffer) == kCVReturnSuccess,
                  let buffer else { throw CocoaError(.fileWriteUnknown) }
            CVPixelBufferLockBaseAddress(buffer, [])
            memset(CVPixelBufferGetBaseAddress(buffer), Int32(index * 40), CVPixelBufferGetBytesPerRow(buffer) * 96)
            CVPixelBufferUnlockBaseAddress(buffer, [])
            for _ in 0..<100 where !input.isReadyForMoreMediaData { try await Task.sleep(for: .milliseconds(10)) }
            guard adaptor.append(buffer, withPresentationTime: CMTime(value: Int64(index), timescale: 12)) else {
                throw writer.error ?? CocoaError(.fileWriteUnknown)
            }
        }
        input.markAsFinished()
        writer.endSession(atSourceTime: CMTime(value: 6, timescale: 12))
        await writer.finishWriting()
        if let error = writer.error { throw error }
        let joined = directory.appending(path:"joined.mp4")
        try await MovieTools.assemble([movie,movie,movie],to:joined)
        let trimmed = directory.appending(path:"trim.mp4")
        try await MovieTools.assemble([joined],to:trimmed,trim:0.25...1.25)
        try await MovieTools.encode(trimmed,to:directory.appending(path:"rate.mp4"),mbps:2,hevc:false)
        #if arch(arm64)
        try await MovieTools.encode(trimmed,to:directory.appending(path:"hevc.mp4"),mbps:2,hevc:true)
        print("HEVC manual export passed.")
        #endif
        print("Three segments, trim and manual bitrate export passed.")
        try await GIFExport.convert(movie, to: file, fps: 12)
        guard let source = CGImageSourceCreateWithURL(file as CFURL, nil),
              CGImageSourceGetCount(source) == 6,
              CGImageSourceCreateImageAtIndex(source, 5, nil)?.width == 128 else {
            throw CocoaError(.fileReadCorruptFile)
        }
        for limit in [64,128,256] {
            let frame = CGImageSourceCreateImageAtIndex(source, 5, nil)!
            let indexed = try GIFExport.indexed(frame, colors:limit)
            precondition(indexed.colorSpace?.model == .indexed)
            let output = directory.appending(path:"palette-\(limit).gif")
            try await GIFExport.convert(movie, to:output, fps:12, colors:limit)
            let gif = CGImageSourceCreateWithURL(output as CFURL, nil)!
            precondition(CGImageSourceGetCount(gif) == 6)
            precondition(CGImageSourceCreateImageAtIndex(gif, 5, nil)?.width == 128)
        }
        let collision = directory.appending(path:"simultaneous.png")
        let writers = ProcessInfo.processInfo.environment["SHAREY_STRESS"] == "1" ? 128 : 12
        try await withThrowingTaskGroup(of:URL.self) { group in
            for i in 0..<writers {
                group.addTask {
                    let staged = directory.appending(path:"staged-\(i)")
                    try Data([UInt8(i)]).write(to:staged)
                    return try CaptureFiles.publish(staged,to:collision)
                }
            }
            var names = Set<URL>()
            var payloads = Set<Data>()
            for try await path in group {
                names.insert(path)
                payloads.insert(try Data(contentsOf:path))
            }
            precondition(names.count == writers && payloads.count == writers)
        }
        print("\(writers) concurrent writes without lost or duplicated payloads passed.")
        let progress = ProgressCheck()
        let other = try await GIFExport.convert(movie,to:file,fps:12) { await progress.record($0) }
        await progress.verify()
        precondition(other.lastPathComponent == "test (2).gif" && FileManager.default.fileExists(atPath:file.path))

        // Simulate a second process, an abrupt exit, and a conflicting recovery name.
        let journalDir = directory.appending(path:"sessions",directoryHint:.isDirectory)
        let id = UUID()
        let pending = RecordingJournal.temporary(file,id:id)
        let existing = directory.appending(path:"test.recovered.mp4")
        try Data("prior".utf8).write(to:existing)
        do {
            let session = try RecordingJournal(id:id,destination:file,in:journalDir)
            try FileManager.default.copyItem(at:movie,to:pending)
            withExtendedLifetime(session) { precondition(RecordingJournal.recover(in:journalDir).isEmpty) }
        }
        let recovered = RecordingJournal.recover(in:journalDir)
        precondition(recovered.count == 1 && recovered[0].lastPathComponent == "test.recovered (2).mp4")
        precondition(FileManager.default.contentsEqual(atPath:movie.path,andPath:recovered[0].path))
        let original = try Data(contentsOf:existing)
        precondition(original == Data("prior".utf8) && RecordingJournal.recover(in:journalDir).isEmpty)
        let clean = try RecordingJournal(id:UUID(),destination:file,in:journalDir)
        clean.clear()
        let remaining = try FileManager.default.contentsOfDirectory(atPath:journalDir.path)
        precondition(remaining.isEmpty)
        print("H.264 to GIF: 6 frames, progress, name conflicts, live session lock and crash recovery verified")
    }
}
