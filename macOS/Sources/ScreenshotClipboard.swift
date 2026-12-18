import AppKit
import Synchronization

// A paste request can arrive before scaling and encoding finish. Only the
// requesting reader waits. The worker never needs the main actor to finish.
private final class PNGProvider: NSObject, NSPasteboardItemDataProvider, Sendable {
    let ready = DispatchGroup()
    let bytes = Mutex<Data?>(nil)

    func pasteboard(_ pasteboard: NSPasteboard?, item: NSPasteboardItem,
                    provideDataForType type: NSPasteboard.PasteboardType) {
        guard type == .png else { return }
        ready.wait()
        if let png = bytes.withLock({ $0 }) { item.setData(png, forType: .png) }
    }
}

@MainActor
final class ScreenshotClipboard {
    private var expiration: Task<Void, Never>?
    #if LAUNCH_CHECKS
    var willClearForTesting: (() -> Void)?
    #endif

    func cancel() {
        expiration?.cancel()
        expiration = nil
    }

    @MainActor
    final class Transfer {
        let started = ContinuousClock.now
        private(set) var announced: Duration = .zero
        var superseded: Bool { if let revision { board.changeCount != revision } else { false } }
        fileprivate let board: NSPasteboard
        fileprivate let revision: Int?
        fileprivate let item = NSPasteboardItem()
        fileprivate let encoded: Task<(CGImage, Data), Error>

        fileprivate init(to board: NSPasteboard, cached: Data?, prepare: @escaping @Sendable () throws -> CGImage) {
            self.board = board
            let provider = PNGProvider()
            provider.ready.enter()
            let simple = UserDefaults.standard.bool(forKey:"FastClipboardPNG")
            encoded = Task.detached(priority: .userInitiated) {
                defer { provider.ready.leave() }
                let output = try prepare()
                let png = try cached ?? CaptureFiles.encodePNG(output, simpleFilter:simple)
                provider.bytes.withLock { $0 = png }
                return (output, png)
            }
            guard item.setDataProvider(provider, forTypes: [.png]) else { revision = nil; return }
            let change = board.clearContents()
            revision = board.writeObjects([item]) ? change : nil
            announced = started.duration(to:.now)
        }
    }

    // Publish the new item synchronously, before closing the selection window.
    func begin(to board: NSPasteboard, cached: Data? = nil, prepare: @escaping @Sendable () throws -> CGImage) -> Transfer {
        cancel()
        return Transfer(to: board, cached:cached, prepare: prepare)
    }

    func finish(_ transfer: Transfer, timeout: Duration?) async throws -> (image: CGImage, png: Data, copied: Bool) {
        let board = transfer.board
        let output: (CGImage, Data)
        do { output = try await transfer.encoded.value }
        catch {
            if let revision = transfer.revision, board.changeCount == revision { board.clearContents() }
            throw error
        }
        let (image, png) = output
        guard let revision = transfer.revision else { return (image, png, false) }
        guard board.changeCount == revision else { return (image, png, false) }
        // Materialize even if nobody pasted yet, so the PNG survives app quit.
        // The item is bound to this revision and rejects stale writes.
        guard transfer.item.setData(png, forType: .png) else { return (image, png, false) }
        if let timeout {
            let deadline = ContinuousClock.now + timeout
            expiration = Task { [weak self] in
                do { try await Task.sleep(until: deadline, clock: .continuous) }
                catch { return }
                guard !Task.isCancelled, let self else { return }
                self.expiration = nil
                if board.changeCount == revision {
                    #if LAUNCH_CHECKS
                    self.willClearForTesting?()
                    #endif
                    board.clearContents()
                }
            }
        }
        return (image, png, true)
    }
}
