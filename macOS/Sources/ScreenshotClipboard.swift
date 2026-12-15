import AppKit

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

    func copy(_ png: Data, to board: NSPasteboard, timeout: Duration?) -> Bool {
        cancel()
        // Capture the ownership change made by this write, never a later writer's revision.
        let revision = board.declareTypes([.png], owner: nil)
        guard board.setData(png, forType: .png) else { return false }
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
        return true
    }
}
