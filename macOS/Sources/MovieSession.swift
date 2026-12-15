import AVFoundation
import ScreenCaptureKit

@MainActor
final class MovieSession {
    let options:RecordingOptions
    let destination:URL
    private let finish:(Result<URL,any Error>)->Void
    private var active:ScreenRecording?
    private var filter:SCContentFilter?
    private var region:CGRect?
    private var clips:[(url:URL,journal:RecordingJournal)] = []
    private var previousTime:Double = 0
    private var previousBytes:Int64 = 0
    private var pausing = false
    private var saving = false
    private var resuming = false
    private var discarding = false
    private(set) var paused = false
    var isStopping:Bool { saving || pausing || resuming || active?.isStopping == true }
    var indicator:String {
        if paused { return "Пауза" }
        if pausing { return "Пауза…" }
        if saving { return "Экспорт…" }
        return active?.indicator ?? "Подготовка…"
    }
    init(destination:URL,options:RecordingOptions,finish:@escaping(Result<URL,any Error>)->Void) {
        self.options = options
        self.destination = destination
        self.finish = finish
    }

    func start(filter:SCContentFilter,region:CGRect?) async {
        self.filter = filter
        self.region = region
        if options.microphone, !(await AVCaptureDevice.requestAccess(for:.audio)) {
            finish(.failure(NSError(domain:"ShareY",code:41,userInfo:[NSLocalizedDescriptionKey:"Микрофон недоступен. Разрешите доступ или отключите микрофон в разделе «Видео и GIF»."])))
            return
        }
        await begin(filter)
    }

    private func begin(_ filter:SCContentFilter) async {
        paused = false
        resuming = true
        let part = ScreenRecording(destination:destination,options:options) { [weak self] result in
            self?.completed(result)
        }
        part.previousTime = previousTime
        part.previousBytes = previousBytes
        active = part
        await part.start(filter:filter,region:region)
        resuming = false
    }

    func togglePause() {
        guard !isStopping,!options.gif,let filter else { return }
        if paused {
            resuming = true
            Task { await begin(filter) }
        } else {
            pausing = true
            active?.stop()
        }
    }

    func stop(discard:Bool = false) {
        guard !isStopping else { return }
        discarding = discard
        if paused { paused = false; finalize() }
        else { active?.stop(discard:discard) }
    }

    private func completed(_ result:Result<URL,any Error>) {
        previousTime += active?.elapsed ?? 0
        active = nil
        if discarding { finalize(); return }
        do {
            let file = try result.get()
            if !pausing && clips.isEmpty && options.bitrate == 0 { finish(.success(file)); return }
            let id = UUID()
            #if LAUNCH_CHECKS
            let journal = try RecordingJournal(id:id,destination:destination,in:destination.deletingLastPathComponent())
            #else
            let journal = try RecordingJournal(id:id,destination:destination)
            #endif
            let hidden = RecordingJournal.temporary(destination,id:id)
            do { try FileManager.default.moveItem(at:file,to:hidden) }
            catch { journal.clear(); throw error }
            previousBytes += Int64((try? hidden.resourceValues(forKeys:[.fileSizeKey]).fileSize) ?? 0)
            clips.append((hidden,journal))
            if pausing {
                pausing = false
                paused = true
            } else { finalize() }
        } catch { recover(error) }
    }

    private func recover(_ error:any Error) {
        var paths = [String]()
        for clip in clips {
            do {
                let url = try RecordingJournal.rescue(clip.url,for:destination)
                clip.journal.clear()
                paths.append(url.path)
            } catch { paths.append(clip.url.path) }
        }
        clips.removeAll()
        if paths.isEmpty { finish(.failure(error)); return }
        let message = ([error.localizedDescription,"Сохранённые фрагменты"] + paths).joined(separator:"\n")
        finish(.failure(NSError(domain:"ShareY",code:42,userInfo:[NSLocalizedDescriptionKey:message])))
    }

    private func finalize() {
        saving = true
        Task {
            let folder = destination.deletingLastPathComponent()
            let joined = folder.appending(path:".\(UUID()).mp4")
            let encoded = folder.appending(path:".\(UUID()).mp4")
            defer {
                try? FileManager.default.removeItem(at:joined)
                try? FileManager.default.removeItem(at:encoded)
            }
            do {
                var published:URL?
                if !discarding {
                    guard let first = clips.first else { throw CocoaError(.fileReadCorruptFile) }
                    var source = first.url
                    if clips.count > 1 {
                        try await MovieTools.assemble(clips.map(\.url),to:joined)
                        source = joined
                    }
                    if options.bitrate > 0 {
                        try await MovieTools.encode(source,to:encoded,mbps:options.bitrate,hevc:options.hevc)
                        source = encoded
                    }
                    published = try CaptureFiles.publish(source,to:destination)
                }
                for clip in clips {
                    if FileManager.default.fileExists(atPath:clip.url.path) { try FileManager.default.removeItem(at:clip.url) }
                    clip.journal.clear()
                }
                clips.removeAll()
                if let published { finish(.success(published)) }
                else { finish(.failure(CancellationError())) }
            } catch { recover(error) }
        }
    }
}
