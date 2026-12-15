import AVFoundation
import Foundation
import VideoToolbox

enum MovieTools {
    static func assemble(_ clips:[URL],to url:URL, trim:ClosedRange<Double>? = nil) async throws {
        let movie = AVMutableComposition()
        var tracks = [AVMutableCompositionTrack]()
        var offset = CMTime.zero
        for clip in clips {
            let asset = AVURLAsset(url:clip)
            let duration = try await asset.load(.duration)
            let video = try await asset.loadTracks(withMediaType:.video)
            let audio = try await asset.loadTracks(withMediaType:.audio)
            guard let first = video.first,duration.seconds > 0 else { throw CocoaError(.fileReadCorruptFile) }
            for (i,source) in ([first]+audio).enumerated() {
                if i == tracks.count {
                    guard let track = movie.addMutableTrack(withMediaType:i == 0 ? .video : .audio,
                                                             preferredTrackID:kCMPersistentTrackID_Invalid) else { throw CocoaError(.fileWriteUnknown) }
                    track.preferredTransform = try await source.load(.preferredTransform)
                    tracks.append(track)
                }
                let range = try await source.load(.timeRange)
                try tracks[i].insertTimeRange(range,of:source,at:offset + range.start)
            }
            offset = offset + duration
        }
        guard offset.seconds > 0, let export = AVAssetExportSession(asset:movie,presetName:
            trim == nil ? AVAssetExportPresetPassthrough : AVAssetExportPresetHighestQuality) else { throw CocoaError(.fileReadCorruptFile) }
        if let trim {
            guard trim.lowerBound >= 0,trim.upperBound <= offset.seconds+0.01,trim.upperBound > trim.lowerBound else {
                throw CocoaError(.fileReadCorruptFile)
            }
            export.timeRange = CMTimeRange(start:CMTime(seconds:trim.lowerBound,preferredTimescale:600),
                                          end:CMTime(seconds:trim.upperBound,preferredTimescale:600))
        }
        try await export.export(to:url,as:.mp4)
        try await verify(url,expected:trim.map { $0.upperBound-$0.lowerBound } ?? offset.seconds)
    }

    static func verify(_ url:URL,expected:Double) async throws {
        let asset = AVURLAsset(url:url)
        let length = try await asset.load(.duration).seconds
        guard length.isFinite, length > 0,abs(length-expected) <= max(0.35,expected*0.005),
              try await !asset.loadTracks(withMediaType:.video).isEmpty else { throw CocoaError(.fileReadCorruptFile) }
    }

    // Only a manually selected bitrate uses a second encoding pass. Interleave
    // tracks so a full writer queue never blocks the audio input.
    static func encode(_ url:URL,to target:URL,mbps:Int,hevc:Bool) async throws {
        let asset = AVURLAsset(url:url)
        let length = try await asset.load(.duration).seconds
        let reader = try AVAssetReader(asset:asset)
        let writer = try AVAssetWriter(outputURL:target,fileType:.mp4)
        var pipes:[(AVAssetReaderTrackOutput,AVAssetWriterInput)] = []
        guard let video = try await asset.loadTracks(withMediaType:.video).first,(1...100).contains(mbps)
        else { throw CocoaError(.fileReadCorruptFile) }
        let size = try await video.load(.naturalSize)
        let audio = try await asset.loadTracks(withMediaType:.audio)
        for (index,track) in ([video]+audio).enumerated() {
            let output = AVAssetReaderTrackOutput(track:track,outputSettings:index == 0 ?
                [kCVPixelBufferPixelFormatTypeKey as String:kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange] : nil)
            output.alwaysCopiesSampleData = false
            let input:AVAssetWriterInput
            if index == 0 {
                input = AVAssetWriterInput(mediaType:.video,outputSettings:[
                    AVVideoCodecKey:hevc ? AVVideoCodecType.hevc : .h264,AVVideoWidthKey:Int(size.width),
                    AVVideoEncoderSpecificationKey:[kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder as String:true],
                    AVVideoHeightKey:Int(size.height),AVVideoCompressionPropertiesKey:[AVVideoAverageBitRateKey:mbps*1_000_000]])
                input.transform = try await video.load(.preferredTransform)
            } else {
                let format = try await track.load(.formatDescriptions).first
                input = AVAssetWriterInput(mediaType:.audio,outputSettings:nil,sourceFormatHint:format)
            }
            guard reader.canAdd(output),writer.canAdd(input) else { throw CocoaError(.fileWriteUnknown) }
            reader.add(output)
            writer.add(input)
            pipes.append((output,input))
        }
        guard reader.startReading(),writer.startWriting() else { throw CocoaError(.fileWriteUnknown) }
        writer.startSession(atSourceTime:.zero)
        var last = ContinuousClock.now
        while !pipes.isEmpty {
            try Task.checkCancellation()
            var advanced = false
            for index in pipes.indices.reversed() {
                let (source,sink) = pipes[index]
                guard sink.isReadyForMoreMediaData else { continue }
                if let sample = source.copyNextSampleBuffer() {
                    guard sink.append(sample) else { throw writer.error ?? CocoaError(.fileWriteUnknown) }
                } else {
                    sink.markAsFinished()
                    pipes.remove(at:index)
                }
                advanced = true
            }
            if let error = reader.error ?? writer.error { throw error }
            if advanced { last = .now }
            else {
                guard last.duration(to:.now) < .seconds(20) else { throw CocoaError(.fileWriteUnknown) }
                try await Task.sleep(for:.milliseconds(4))
            }
        }
        await writer.finishWriting()
        guard writer.status == .completed else { throw writer.error ?? CocoaError(.fileWriteUnknown) }
        try await verify(target,expected:length)
    }
}
