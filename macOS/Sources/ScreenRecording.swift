import AVFoundation
import Foundation
import ScreenCaptureKit

@MainActor
final class ScreenRecording: NSObject, SCStreamDelegate, SCRecordingOutputDelegate {
    private let destination: URL
    private let temporaryURL: URL
    private let sessionID = UUID()
    private var journal: RecordingJournal?
    private var gifProgress: Int?
    private var lowSpace = false
    private var spaceMonitor: Task<Void,Never>?

    nonisolated private static func availableBytes(_ folder:URL) async -> Int? {
        var probe = folder
        probe.removeAllCachedResourceValues()
        return try? probe.resourceValues(forKeys:[.volumeAvailableCapacityKey]).volumeAvailableCapacity
    }
    var elapsed:Double { expectedDuration > 0 ? expectedDuration : startedAt.map { max(0,ProcessInfo.processInfo.systemUptime-$0) } ?? 0 }
    var previousTime:Double = 0
    var previousBytes:Int64 = 0
    var indicator: String {
        if let gifProgress { return "GIF \(gifProgress)%" }
        if isStopping { return discard ? "Отмена…" : "Сохранение…" }
        let seconds = Int(previousTime + elapsed)
        let size = output?.recordedFileSize ?? 0
        let time = seconds >= 3600
            ? String(format:"%d:%02d:%02d",seconds/3600,seconds/60%60,seconds%60)
            : String(format:"%02d:%02d",seconds/60,seconds%60)
        return time + " · " + ByteCountFormatter.string(fromByteCount:previousBytes + Int64(size),countStyle:.file) + (lowSpace ? " ⚠︎ Мало места" : "")
    }
    let options: RecordingOptions
    private var watchdog: Task<Void, Never>?
    private var discard = false
    private let onFinish: (Result<URL, any Error>) -> Void
    private var stream: SCStream?
    // Keep the delegate bridge alive through the final file callback.
    private var output: SCRecordingOutput?
    private var startedAt: TimeInterval?
    private var expectedDuration: TimeInterval = 0
    private var finalizing = false
    private var finished = false
    private(set) var isStopping = false

    init(destination: URL, options: RecordingOptions, onFinish: @escaping (Result<URL, any Error>) -> Void) {
        self.options = options
        self.destination = destination
        self.temporaryURL = RecordingJournal.temporary(destination,id:sessionID)
        self.onFinish = onFinish
    }

    func start(filter: SCContentFilter, region: CGRect?) async {
        let configuration = ScreenCapture.configuration(for: filter, region: region)
        let limit = options.maxWidth > 0 ? options.maxWidth : 3840
        let scale = min(1, Double(limit) / Double(configuration.width), 2160.0 / Double(configuration.height))
        configuration.width = max(2, Int(Double(configuration.width) * scale) & ~1)
        configuration.height = max(2, Int(Double(configuration.height) * scale) & ~1)
        configuration.minimumFrameInterval = CMTime(value: 1, timescale: Int32(options.fps))
        configuration.showsCursor = options.cursor
        configuration.capturesAudio = options.systemSound
        configuration.excludesCurrentProcessAudio = true
        configuration.captureMicrophone = options.microphone

        let settings = SCRecordingOutputConfiguration()
        settings.outputURL = temporaryURL
        settings.outputFileType = .mp4
        if options.hevc {
            guard settings.availableVideoCodecTypes.contains(.hevc) else {
                finish(.failure(Self.problem("HEVC недоступен. Выберите H.264.")))
                return
            }
            settings.videoCodecType = .hevc
        } else { settings.videoCodecType = .h264 }
        let stream = SCStream(filter: filter, configuration: configuration, delegate: self)
        self.stream = stream
        do {
            let folder = destination.deletingLastPathComponent()
            if let free = await Self.availableBytes(folder) {
                guard free >= 100_000_000 else { throw Self.problem("Для записи осталось меньше 100 МБ. Освободите место на диске.") }
                lowSpace = free < 500_000_000
            }
            guard !finished, !isStopping else { return }
            #if !LAUNCH_CHECKS
            journal = try RecordingJournal(id:sessionID,destination:destination)
            #endif
            let output = SCRecordingOutput(configuration: settings, delegate: self)
            self.output = output
            try stream.addRecordingOutput(output)
            try await stream.startCapture()
            guard !finished, !isStopping else { return }
            startedAt = ProcessInfo.processInfo.systemUptime
            spaceMonitor = Task(priority:.utility) { [weak self] in
                while !Task.isCancelled {
                    do { try await Task.sleep(for:.seconds(1)) } catch { return }
                    let free = await Self.availableBytes(folder)
                    guard let self, !Task.isCancelled else { return }
                    if let free { self.lowSpace = free < 500_000_000 }
                }
            }
        } catch {
            finish(.failure(error))
        }
    }

    func stop(discard: Bool = false) {
        guard !isStopping, !finished else { return }
        self.discard = discard
        if discard { journal?.clear(); journal = nil }
        isStopping = true
        spaceMonitor?.cancel()
        if let startedAt { expectedDuration = ProcessInfo.processInfo.systemUptime - startedAt }
        watchdog = Task { [weak self] in
            do { try await Task.sleep(for: .seconds(8)) } catch { return }
            self?.fail(Self.problem("Система не завершила запись вовремя."))
        }
        stream?.stopCapture { [weak self] error in
            Task { @MainActor in
                guard let self, !self.finished, !self.finalizing else { return }
                if let error { self.fail(error); return }
                // Some OS versions can complete stop before delivering the file callback.
                // Only use the fallback once the stream stopped and AVFoundation can open the movie.
                for _ in 0..<6 {
                    try? await Task.sleep(for: .seconds(1))
                    guard !self.finished, !self.finalizing else { return }
                    if (try? await Self.movieDuration(self.temporaryURL)) != nil {
                        await self.publish()
                        return
                    }
                }
            }
        }
    }

    private static func problem(_ reason: String) -> NSError {
        NSError(domain: "ShareY.Recording", code: 2, userInfo: [NSLocalizedDescriptionKey: reason])
    }

    private static func movieDuration(_ url: URL) async throws -> Double {
        let asset = AVURLAsset(url: url)
        let duration = try await asset.load(.duration).seconds
        guard duration.isFinite, duration > 0, try await asset.load(.isPlayable),
              try await !asset.loadTracks(withMediaType: .video).isEmpty else {
            throw problem("В файле нет воспроизводимого видео.")
        }
        return duration
    }

    nonisolated func stream(_ stream: SCStream, didStopWithError error: any Error) {
        Task { @MainActor in fail(error) }
    }

    nonisolated func recordingOutput(_ recordingOutput: SCRecordingOutput, didFailWithError error: any Error) {
        Task { @MainActor in fail(error) }
    }

    private func fail(_ error: any Error) {
        guard !finished, !finalizing else { return }
        if !isStopping { stream?.stopCapture(completionHandler: nil) }
        finish(.failure(error))
    }

    nonisolated func recordingOutputDidFinishRecording(_ recordingOutput: SCRecordingOutput) {
        Task { @MainActor in await publish() }
    }

    private func publish() async {
        guard !finished, !finalizing else { return }
        guard isStopping else {
            fail(Self.problem("Запись прервалась до команды остановки."))
            return
        }
        finalizing = true
        watchdog?.cancel()
        stream = nil
        output = nil
        do {
            if discard {
                try FileManager.default.removeItem(at: temporaryURL)
                finish(.failure(CancellationError()))
                return
            }
            let duration = try await Self.movieDuration(temporaryURL)
            if options.systemSound || options.microphone {
                let audio = try await AVURLAsset(url:temporaryURL).loadTracks(withMediaType:.audio)
                guard !audio.isEmpty else { throw Self.problem("Запись завершена без запрошенной звуковой дорожки.") }
            }
            if duration + 2 < expectedDuration {
                throw Self.problem(String(format: "Запись неполная. Сохранено %.2f с из %.1f с.", duration, expectedDuration))
            }
            let published: URL
            if options.gif {
                gifProgress = 0
                published = try await GIFExport.convert(temporaryURL, to:destination, fps:options.fps, colors:options.colors) { [weak self] value in
                    await self?.setProgress(value)
                }
                try? FileManager.default.removeItem(at: temporaryURL)
            } else {
                published = try CaptureFiles.publish(temporaryURL,to:destination)
            }
            finish(.success(published))
        } catch {
            finish(.failure(error))
        }
    }

    private func setProgress(_ value: Int) { gifProgress = value }

    private func finish(_ result: Result<URL, any Error>) {
        guard !finished else { return }
        finished = true
        spaceMonitor?.cancel()
        watchdog?.cancel()
        stream = nil
        output = nil
        if case .failure(let cause) = result, FileManager.default.fileExists(atPath: temporaryURL.path) {
            let path: URL
            do {
                path = try RecordingJournal.rescue(temporaryURL,for:destination)
                journal?.clear()
            } catch {
                path = temporaryURL
            }
            let detail = "\(cause.localizedDescription)\nПроверьте промежуточную запись в \(path.path)"
            onFinish(.failure(NSError(domain: "ShareY.Recording", code: 1,
                                      userInfo: [NSLocalizedDescriptionKey: detail])))
            return
        }
        journal?.clear()
        onFinish(result)
    }
}
