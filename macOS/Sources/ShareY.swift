import AppKit
import CoreGraphics
import OSLog
import Vision
import UniformTypeIdentifiers
import SwiftUI
import ScreenCaptureKit

#if !LAUNCH_CHECKS
@main
enum ShareY {
    @MainActor
    static func main() {
        let app = NSApplication.shared
        let delegate = ShareYApp()
        app.delegate = delegate
        app.run()
        withExtendedLifetime(delegate) {}
    }
}
#endif

@MainActor
final class ShareYApp: NSObject, NSApplicationDelegate, NSMenuDelegate {
    private enum CaptureMode { case region, window, windowRegion, retinaRegion, display, repeatRegion, multi, scroll, text }

    private lazy var statusItem = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
    let menu = NSMenu()
    private let picker = RegionPicker()
    private let log = Logger(subsystem: "com.bodring.sharey.mac", category: "Lifecycle")
    private var controls: ControlWindow?
    private var editor: NSWindow?
    private var sampler: NSColorSampler?
    private var previews:[ShotPreview] = []
    private let screenshotClipboard = ScreenshotClipboard()
    private var feedback: Task<Void, Never>?
    private var message: String?
    private var hotkeys: Hotkeys?
    private var unavailableHotkeys: [Hotkey] = []
    private var lastExternalPID: pid_t?
    private var countingDown = false
    private var exporting = false
    private var afterExport: (() -> Void)?
    private var saveTail: Task<URL?,Never>?
    private var pendingSaves = 0
    private var saveErrors: [Error] = []
    private var busy = false {
        didSet { refreshControls() }
    }
    private var recording: MovieSession?
    private var recordingTicker: Task<Void,Never>?
    private var interruptedFiles = [URL]()
    private var waitingToQuit = false
    private var hasRequestedPermission = false
    private var lastAccess: Bool?
    private let screenshotKey = "LastScreenshot"
    private let recordingKey = "LastRecording"

    // A local save remains available for quick OCR until quit, even when
    // persistent history is off. Never fall back after deleting that file.
    private var sessionScreenshot: URL?
    private var ocrSource: URL? {
        guard let file = sessionScreenshot else { return lastScreenshot }
        return FileManager.default.fileExists(atPath: file.path) ? file : nil
    }
    private var lastScreenshot: URL? { existingFile(for: screenshotKey) }
    private var lastRecording: URL? { existingFile(for: recordingKey) }

    func applicationDidFinishLaunching(_ notification: Notification) {
        installEditMenu()
        if BrowserHost.invoked {
            Task { await renderBrowser() }
            return
        }
        #if !LAUNCH_CHECKS
        Task(priority:.utility) { await CaptureLedger.shared.clean() }
        Task { [weak self] in
            let found = await Task.detached(priority:.utility) { RecordingJournal.recover() }.value
            guard let self, !found.isEmpty else { return }
            self.interruptedFiles = found
            self.refreshControls()
        }
        #endif
        menu.delegate = self
        menu.autoenablesItems = false
        menuNeedsUpdate(menu)
        rememberFrontmost(NSWorkspace.shared.frontmostApplication)
        NSWorkspace.shared.notificationCenter.addObserver(
            self, selector: #selector(appChanged(_:)),
            name: NSWorkspace.didActivateApplicationNotification, object: nil
        )
        let hotkeys = Hotkeys { [weak self] in self?.perform($0) }
        self.hotkeys = hotkeys
        retryHotkeys()
        NSWorkspace.shared.notificationCenter.addObserver(
            self, selector: #selector(retryHotkeys), name: NSWorkspace.didWakeNotification, object: nil
        )
        NotificationCenter.default.addObserver(
            self, selector: #selector(displaysChanged),
            name: NSApplication.didChangeScreenParametersNotification, object: nil
        )
        log.notice("Started. Unavailable hotkeys: \(self.unavailableHotkeys.count)")
        if Destination.current != nil { Task { await Delivery.shared.retry() } }
        let hidden = UserDefaults.standard.bool(forKey: ControlWindow.startHiddenKey)
            || CommandLine.arguments.contains("--tray")
        if CommandLine.arguments.contains("--settings") {
            openSettings()
        } else if !hidden {
            showControls()
        } else {
            _ = screenAccess()
        }
        // Let the initial window layout finish before AppKit negotiates the menu bar frame.
        DispatchQueue.main.async { [weak self] in self?.installStatusItem() }
    }

    private func installStatusItem() {
        if let button = statusItem.button {
            button.image = statusIcon("camera.viewfinder")
            if button.image == nil { button.title = "Y" }
            button.toolTip = "ShareY"
            button.setAccessibilityLabel("ShareY")
        }
        statusItem.menu = menu
        if statusItem.button == nil && controls?.isVisible != true { showControls() }
    }

    private func installEditMenu() {
        // An accessory application still needs responder-chain shortcuts in text fields.
        let main = NSMenu()
        let app = NSMenu(title: "ShareY")
        app.addItem(withTitle: "Закрыть окно", action: #selector(NSWindow.performClose(_:)), keyEquivalent: "w")
        app.addItem(withTitle: "Выйти из ShareY", action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")
        main.addItem(withTitle: app.title, action: nil, keyEquivalent: "").submenu = app
        let edit = NSMenu(title: "Правка")
        edit.addItem(withTitle: "Вырезать", action: #selector(NSText.cut(_:)), keyEquivalent: "x")
        edit.addItem(withTitle: "Скопировать", action: #selector(NSText.copy(_:)), keyEquivalent: "c")
        edit.addItem(withTitle: "Вставить", action: #selector(NSText.paste(_:)), keyEquivalent: "v")
        edit.addItem(withTitle: "Выделить всё", action: #selector(NSText.selectAll(_:)), keyEquivalent: "a")
        main.addItem(withTitle: edit.title, action: nil, keyEquivalent: "").submenu = edit
        NSApp.mainMenu = main
    }

    func applicationShouldHandleReopen(_ sender: NSApplication, hasVisibleWindows flag: Bool) -> Bool {
        guard !BrowserHost.invoked else { return false }
        showControls()
        return false
    }

    func applicationDidBecomeActive(_ notification: Notification) {
        refreshControls()
    }

    @objc private func displaysChanged() {
        picker.cancel()
        (editor as? RegionEditor)?.displaysChanged()
        if let controls, controls.isVisible, controls.screen == nil { controls.center() }
        controls?.updateSizeLimits()
        if !busy { refreshControls() }
    }

    @objc private func retryHotkeys() {
        if Preferences()[KEYS] == 0 {
            hotkeys?.unregister()
            unavailableHotkeys = []
        } else {
            unavailableHotkeys = hotkeys?.register() ?? Hotkey.allCases
        }
        refreshControls()
    }

    @objc private func showControls() {
        if let editor {
            editor.makeKeyAndOrderFront(nil)
            NSApp.activate()
            return
        }
        if let modal = NSApp.modalWindow {
            modal.makeKeyAndOrderFront(nil)
            NSApp.activate()
            return
        }
        picker.cancel()
        if controls == nil {
            let window = ControlWindow()
            window.captureDisplay = { [weak self] screen,region in
                self?.capture(region ? .region : .display,on:screen)
            }
            window.collect = { [weak self] scroll in self?.capture(scroll ? .scroll : .multi) }
            window.showPreviewExample = { [weak self] in
                guard let self, let image = ShotPreview.example() else { return }
                self.showPreview(image, file:nil, screen:self.controls?.screen)
            }
            window.pin = { [weak self] url in
                guard let src = CGImageSourceCreateWithURL(url as CFURL,nil),
                      let image = CGImageSourceCreateImageAtIndex(src,0,nil) else { return }
                self?.showPreview(image,file:nil,pinned:true)
            }
            window.openProject = { [weak self] in self?.openProject() }
            window.performCommand = { [weak self] key in self?.perform(key) }
            window.captureText = { [weak self] in self?.captureText() }
            window.captureWindowRegion = { [weak self] in self?.captureWindowRegion() }
            window.captureRetinaRegion = { [weak self] in self?.captureRetinaRegion() }
            window.retryKeys = { [weak self] in self?.retryHotkeys() }
            window.requestAccess = { [weak self] in
                _ = self?.requestScreenPermission()
                self?.refreshControls()
            }
            window.showFolder = { [weak self] in self?.openFolder() }
            window.settingsChanged = { [weak self] in
                let settings = Preferences()
                if settings.clipboardTimeout == nil { self?.screenshotClipboard.cancel() }
                if !UserDefaults.standard.bool(forKey:"ShowPreview"), let self {
                    for panel in self.previews { panel.dismissTransient() }
                }
                if let controls = self?.controls { settings.apply(to: controls) }
                self?.retryHotkeys()
            }
            window.edit = { [weak self] in self?.editFile($0) }
            window.recognize = { [weak self] in self?.recognize($0) }
            window.pdf = { [weak self] in self?.renderPDF() }
            window.fullRecording = { [weak self] in self?.startRecording(regionOnly: false, gif: $0) }
            window.discard = { [weak self] in self?.discardRecording() }
            window.forceEdit = { [weak self] in self?.captureForEditing() }
            window.onClose = { [weak self] in self?.controls = nil }
            window.showRecent = { [weak self] url in
                if !NSWorkspace.shared.open(url) { self?.refreshControls() }
            }
            controls = window
        }
        if let controls {
            if controls.isMiniaturized { controls.deminiaturize(nil) }
            Preferences().apply(to: controls)
        }
        controls?.makeKeyAndOrderFront(nil)
        NSApp.activate()
        refreshControls()
        log.notice("Control window visible: \(self.controls?.isVisible == true)")
    }

    @objc private func openSettings() {
        showControls()
        controls?.state.go(.general)
    }

    @objc private func openShortcuts() {
        showControls()
        controls?.state.go(.keys)
    }

    @objc private func openGallery() {
        guard Preferences()[HISTORY_ON] == 1 else { return }
        showControls()
        controls?.state.go(.gallery)
    }

    private func screenAccess() -> Bool {
        let access = CGPreflightScreenCaptureAccess()
        if access != lastAccess {
            log.notice("Screen capture access: \(access)")
            lastAccess = access
        }
        if access { hasRequestedPermission = false }
        return access
    }

    private func refreshControls() {
        guard let controls, controls.isVisible else { return }
        if !busy {
            let available = RetinaCapture.offered(for:lastExternalPID)
            if controls.state.retinaAvailable != available { controls.state.retinaAvailable = available }
        }
        let access = screenAccess()
        controls.update(busy: busy, recording: recording != nil, stopping: recording?.isStopping == true,
                        canReadText: ocrSource != nil, unavailable: unavailableHotkeys + systemConflicts.filter { !unavailableHotkeys.contains($0) },
                        hasAccess: access, requested: hasRequestedPermission,
                        message: message ?? (interruptedFiles.isEmpty ? nil : "В меню ShareY есть прерванные записи"), files: recentFiles,
                        gif: recording?.options.gif == true)
        updateRecordingIndicator()
    }

    private var recentFiles: [URL] {
        guard Preferences()[HISTORY_ON] == 1 else { return [] }
        let paths = UserDefaults.standard.stringArray(forKey: "RecentFiles")
            ?? [lastScreenshot?.path, lastRecording?.path].compactMap { $0 }
        return paths.prefix(10).filter { FileManager.default.fileExists(atPath: $0) }
            .map { URL(fileURLWithPath: $0) }
    }

    private func rememberFile(_ url: URL, forKey key: String) {
        guard Preferences()[HISTORY_ON] == 1 else { return }
        let paths = recentFiles.filter { $0 != url }.prefix(9).map(\.path)
        UserDefaults.standard.set([url.path] + paths, forKey: "RecentFiles")
        UserDefaults.standard.set(url.path, forKey: key)
    }

    private func confirm(_ text: String, shot: Bool = false) {
        if Preferences()[shot ? CAPTURE_SOUND : ACTION_SOUND] == 1 {
            NSSound(named: shot ? "CaptureSound" : "ActionCompletedSound")?.play()
        }
        feedback?.cancel()
        message = text
        statusItem.button?.image = statusIcon("checkmark.circle.fill")
        statusItem.button?.toolTip = text
        refreshControls()
        feedback = Task { [weak self] in
            do { try await Task.sleep(for: .seconds(2)) } catch { return }
            self?.resetFeedback()
        }
    }

    private func resetFeedback() {
        feedback?.cancel()
        message = nil
        statusItem.button?.image = statusIcon("camera.viewfinder")
        statusItem.button?.toolTip = "ShareY"
        refreshControls()
    }

    func applicationWillTerminate(_ notification: Notification) {
        log.notice("Terminating")
        screenshotClipboard.cancel()
        feedback?.cancel()
        picker.cancel()
        hotkeys?.unregister()
        NotificationCenter.default.removeObserver(self)
        NSWorkspace.shared.notificationCenter.removeObserver(self)
    }

    func applicationShouldTerminate(_ sender: NSApplication) -> NSApplication.TerminateReply {
        guard recording != nil else {
            if busy {
                picker.cancel()
                if let editor { editor.makeKeyAndOrderFront(nil) }
                return .terminateCancel
            }
            if pendingSaves > 0 {
                waitingToQuit = true
                return .terminateLater
            }
            return .terminateNow
        }
        if recording?.isStopping == true { return .terminateCancel }
        if !busy {
            waitingToQuit = true
            stopRecording()
            return .terminateLater
        }
        return .terminateCancel
    }

    private var systemConflicts: [Hotkey] {
        guard Preferences()[KEYS] == 1 else { return [] }
        let system = Hotkey.activeSystemBindings()
        return Hotkey.allCases.filter { system.contains($0.binding) }
    }

    func menuNeedsUpdate(_ menu: NSMenu) {
        menu.removeAllItems()
        add("Открыть ShareY…", #selector(showControls))
        if Preferences()[HISTORY_ON] == 1 { add("Галерея…", #selector(openGallery)) }
        let recent = recentFiles
        if !recent.isEmpty {
            let parent = NSMenuItem(title:uiString("Недавние файлы"), action:nil, keyEquivalent:"")
            let submenu = NSMenu()
            for file in recent {
                let item = submenu.addItem(withTitle:file.lastPathComponent,action:#selector(openRecent(_:)),keyEquivalent:"")
                item.target = self
                item.representedObject = file
                item.toolTip = file.path
            }
            parent.submenu = submenu
            parent.isEnabled = true
            menu.addItem(parent)
        }
        add("Настройки…", #selector(openSettings))
        menu.addItem(.separator())
        let canCapture = !busy && recording == nil
        if countingDown { add("Отменить отложенный снимок",#selector(cancelTimer)) }
        add("Снимок области", #selector(captureRegion), key: .region, enabled: canCapture)
        add("Скопировать текст области", #selector(captureText), enabled:canCapture)
        add("Повторить область",#selector(repeatRegion),key:.repeatRegion,enabled:canCapture)
        add("Область с разметкой…", #selector(captureForEditing), enabled: canCapture)
        add("Рендеринг PDF…", #selector(renderPDF), enabled: canCapture)
        add("Снимок активного окна", #selector(captureWindow), key: .window, enabled: canCapture)
        add("Область активного окна 1:1…", #selector(captureWindowRegion), enabled: canCapture)
        if canCapture && RetinaCapture.offered(for:lastExternalPID) {
            add("Область окна · HiDPI…", #selector(captureRetinaRegion), enabled: canCapture)
        }
        add("Снимок монитора под указателем", #selector(captureDisplay), key: .display, enabled: canCapture)
        menu.addItem(.separator())
        if let recording {
            add(recording.isStopping ? "Сохранение записи…" : "Остановить запись",
                #selector(toggleRecording), key: recording.options.gif ? .gif : .recording, enabled: !busy && !recording.isStopping)
            if !recording.options.gif {
                add(recording.paused ? "Продолжить запись" : "Пауза",#selector(pauseRecording),enabled:!busy && !recording.isStopping)
            }
            add("Отменить запись", #selector(discardRecording), enabled: !busy && !recording.isStopping)
        } else {
            add("Записать область (MP4)", #selector(toggleRecording), key: .recording, enabled: !busy)
            add("Записать монитор (MP4)", #selector(recordDisplay), enabled: !busy)
            add("Записать область (GIF)", #selector(toggleGIF), key: .gif, enabled: !busy)
            add("Записать монитор (GIF)", #selector(recordDisplayGIF), enabled: !busy)
        }
        menu.addItem(.separator())
        add("Пипетка", #selector(pickColor), key: .picker, enabled: canCapture)
        add("Скопировать текст с последнего снимка", #selector(copyText), key: .ocr, enabled: ocrSource != nil && canCapture)
        add("Открыть последний снимок в «Просмотре»", #selector(openScreenshot), enabled: lastScreenshot != nil)
        add("Разметить последний снимок…", #selector(editScreenshot), enabled: lastScreenshot != nil && canCapture)
        if !interruptedFiles.isEmpty {
            add("\(uiString("Показать прерванные записи в Finder")) (\(interruptedFiles.count))", #selector(showInterrupted))
        }
        add("Открыть проект…", #selector(openProject), enabled: canCapture)
        add("Открыть последнюю запись", #selector(openRecording), enabled: lastRecording != nil)
        add("Папка ShareY", #selector(openFolder))
        if Preferences()[KEYS] == 1 {
            let conflicts = systemConflicts
            if !conflicts.isEmpty {
                menu.addItem(.separator())
                let labels = conflicts.map(\.label).joined(separator: ", ")
                add("\(uiString("Сочетание используется в macOS")) · \(labels)…", #selector(openShortcuts), enabled: !busy)
            }
        }
        if !unavailableHotkeys.isEmpty {
            menu.addItem(.separator())
            let keys = unavailableHotkeys.map(\.label).joined(separator: ", ")
            add("\(uiString("Недоступны сочетания")) · \(keys)", nil, enabled: false)
            add("Повторить регистрацию", #selector(retryHotkeys), enabled: !busy)
        }
        menu.addItem(.separator())
        add("Выйти из ShareY", #selector(quit), enabled: !busy)
    }

    private func add(_ title: String, _ action: Selector?, key: Hotkey? = nil, enabled: Bool = true) {
        let item = NSMenuItem(title: uiString(title), action: action, keyEquivalent: "")
        item.target = self
        item.isEnabled = enabled
        if let key, Preferences()[KEYS] == 1, !unavailableHotkeys.contains(key) {
            if !key.label.isEmpty { item.title += "    " + key.label }
        }
        menu.addItem(item)
    }

    private func perform(_ key: Hotkey) {
        guard NSApp.modalWindow == nil else { return }
        menu.cancelTracking()
        switch key {
        case .repeatRegion: repeatRegion()
        case .region: captureRegion()
        case .window: captureWindow()
        case .display: captureDisplay()
        case .recording: toggleRecording()
        case .ocr: copyText()
        case .gif: toggleGIF()
        case .picker: pickColor()
        }
    }

    @objc private func appChanged(_ notification: Notification) {
        rememberFrontmost(notification.userInfo?[NSWorkspace.applicationUserInfoKey] as? NSRunningApplication)
        if controls?.isVisible == true { refreshControls() }
    }

    @objc private func openRecent(_ sender: NSMenuItem) {
        guard let url = sender.representedObject as? URL, recentFiles.contains(url) else { return }
        NSWorkspace.shared.open(url)
    }

    private func rememberFrontmost(_ app: NSRunningApplication?) {
        guard let app, app.processIdentifier != ProcessInfo.processInfo.processIdentifier else { return }
        lastExternalPID = app.processIdentifier
    }

    @objc private func repeatRegion() { capture(.repeatRegion) }
    @objc private func cancelTimer() { countingDown = false }
    @objc private func captureRegion() { capture(.region) }
    @objc private func captureText() { capture(.text) }
    @objc private func captureForEditing() { capture(.region, edit: true) }

    @objc private func renderPDF() {
        guard !busy, recording == nil else { return }
        run {
            guard let output = try SourceRender.pdf() else { return }
            var preferences = Preferences()
            preferences[EXPORT_SCALE] = 100
            try await self.annotate(output, preferences: preferences)
        }
    }

    private func renderBrowser() async {
        defer { NSApp.terminate(nil) }
        var stage = "preview"
        do {
            guard let request = try SourceRender.choose(await BrowserHost.receive()) else {
                try BrowserHost.send(["type": "cancel"])
                return
            }
            stage = "render"
            try BrowserHost.send(request)
            let image = try await BrowserHost.receive(request: request)
            stage = "annotations"
            let window = EditorWindow(image: image)
            guard let output = await window.edit() else {
                try BrowserHost.send(["type": "cancel"])
                return
            }
            stage = "save"
            var preferences = Preferences()
            preferences[EXPORT_SCALE] = 100
            try await export(output, region: true, preferences: preferences)
            try BrowserHost.send(["type": "saved"])
        } catch {
            try? BrowserHost.send(["type": "error", "message": stage])
        }
    }
    @objc private func editScreenshot() {
        if let url = lastScreenshot { editFile(url) }
    }

    private func editFile(_ url: URL) {
        guard !busy, recording == nil else { return }
        run {
            let image = try await Task.detached {
                guard let source = CGImageSourceCreateWithURL(url as CFURL, nil),
                      let image = CGImageSourceCreateImageAtIndex(source, 0, nil) else {
                    throw CocoaError(.fileReadCorruptFile)
                }
                return image
            }.value
            try await self.annotate(image, preferences: Preferences())
        }
    }

    @objc private func openProject() {
        guard !busy, recording == nil else { return }
        let panel = NSOpenPanel()
        panel.title = "Открыть проект ShareY"
        panel.allowsMultipleSelection = false
        guard panel.runModal() == .OK, let url = panel.url else { return }
        run {
            let data = try await Task.detached { try Data(contentsOf:url,options:.mappedIfSafe) }.value
            let (image,marks) = try MarkProject.decode(data)
            try await self.annotate(image,preferences:Preferences(),marks:marks)
        }
    }

    private func annotate(_ image: CGImage, preferences: Preferences, marks:[Mark] = []) async throws {
        let editor = EditorWindow(image:image,marks:marks)
        self.editor = editor
        let output = await editor.edit()
        self.editor = nil
        guard let output else { return }
        var settings = preferences
        settings[EXPORT_SCALE] = editor.remainingScale
        try await export(output, region: true, preferences: settings)
    }

    @objc private func pickColor() {
        guard !busy, recording == nil else { return }
        busy = true
        sampler = NSColorSampler()
        sampler?.show { [weak self] selected in
            Task { @MainActor in
                guard let self else { return }
                self.sampler = nil
                self.busy = false
                guard let color = selected?.usingColorSpace(.sRGB) else { return }
                let r = Int32((color.redComponent * 255).rounded())
                let g = Int32((color.greenComponent * 255).rounded())
                let b = Int32((color.blueComponent * 255).rounded())
                let text: String
                switch UserDefaults.standard.integer(forKey: "ColorFormat") {
                case 1: text = "rgb(\(r), \(g), \(b))"
                case 2:
                    let hsl = syHSL(r, g, b)
                    text = "hsl(\(hsl.h), \(hsl.s)%, \(hsl.l)%)"
                default: text = String(format: "#%02X%02X%02X", r, g, b)
                }
                NSPasteboard.general.clearContents()
                if NSPasteboard.general.setString(text, forType: .string) {
                    self.confirm("Скопирован цвет \(text)")
                } else { self.showError(CaptureFailure.clipboardUnavailable) }
            }
        }
    }
    @objc private func captureWindow() { capture(.window) }
    @objc private func captureWindowRegion() { capture(.windowRegion) }
    @objc private func captureRetinaRegion() { capture(.retinaRegion) }
    @objc private func captureDisplay() { capture(.display) }

    private func capture(_ mode: CaptureMode, edit: Bool = false, on chosen:NSScreen? = nil) {
        if exporting && busy && recording == nil {
            if afterExport == nil { afterExport = { [weak self] in self?.capture(mode,edit:edit,on:chosen) } }
            return
        }
        guard !busy, recording == nil else { return }
        rememberFrontmost(NSWorkspace.shared.frontmostApplication)
        let windowPID = lastExternalPID
        var preferences = Preferences()
        // Keep legacy INI/profile values intact, but never enlarge captured pixels.
        preferences[EXPORT_SCALE] = 100
        let initialScreen = chosen ?? ScreenCapture.display(under:NSEvent.mouseLocation)
        run {
            var screen = initialScreen
            guard self.requestScreenPermission() else { return }
            let restoreOnCancel = self.controls?.isVisible == true
            self.controls?.orderOut(nil)
            defer {
                if restoreOnCancel, let panel = self.controls, !panel.isVisible { self.showControls() }
            }
            let seconds = Int(syCaptureDelay(Int32(clamping:UserDefaults.standard.integer(forKey:"CaptureDelay"))))
            if seconds > 0 {
                self.countingDown = true
                defer { self.statusItem.button?.title = ""; self.countingDown = false }
                for tick in (1...seconds).reversed() {
                    self.statusItem.button?.title = " \(tick)"
                    try await Task.sleep(for:.seconds(1))
                    guard self.countingDown else { if restoreOnCancel { self.showControls() }; return }
                }
            }
            let image: CGImage
            let frameStart = ContinuousClock.now
            let isolated = mode == .windowRegion || mode == .retinaRegion
            var retina: RetinaCapture.Source?
            if mode == .window || isolated {
                let window = try await ScreenCapture.activeWindow(for: windowPID)
                let filter = SCContentFilter(desktopIndependentWindow: window)
                var options = preferences
                if isolated { options[SHADOW] = 0 }
                if mode == .retinaRegion, filter.pointPixelScale == 1,
                   let host = RetinaCapture.eligibleScreen(for:window.frame) {
                    screen = host
                    options[CURSOR] = 0
                    if !AXIsProcessTrusted() {
                        // Ask only for this explicit command, before covering the desktop.
                        _ = AXIsProcessTrustedWithOptions(["AXTrustedCheckOptionPrompt":true] as CFDictionary)
                        return
                    }
                    if let windowPID {
                        retina = RetinaCapture.Source(pid:windowPID,id:window.windowID,frame:window.frame,
                                                       scale:filter.pointPixelScale,preferences:options)
                    }
                }
                image = try await ScreenCapture.screenshot(filter:filter,preferences:options,nativeOnly:isolated)
                CaptureTimings.shared.frame = frameStart.duration(to:.now)
            } else {
                guard let screen, let id = ScreenCapture.displayID(for: screen) else {
                    throw CaptureFailure.displayUnavailable
                }
                guard NSScreen.screens.contains(where:{ ScreenCapture.displayID(for:$0) == id }) else {
                    throw CaptureFailure.displayUnavailable
                }
                if mode == .multi || mode == .scroll {
                    var clean = preferences
                    clean[CURSOR] = 0
                    let parts = try await CaptureSeries.collect(screen:screen,picker:self.picker,scrolling:mode == .scroll) { rect in
                        guard NSScreen.screens.contains(screen) else { throw CaptureFailure.displayUnavailable }
                        let current = try await ScreenCapture.displayFilter(for:id)
                        return try await ScreenCapture.screenshot(filter:current,region:rect,preferences:clean)
                    }
                    guard let parts else { if restoreOnCancel { self.showControls() }; return }
                    try await self.annotate(parts,preferences:preferences)
                    if restoreOnCancel { self.showControls() }
                    return
                }
                let filter = try await ScreenCapture.displayFilter(for:id)
                let frame = try await ScreenCapture.screenshot(filter: filter, preferences: preferences)
                CaptureTimings.shared.frame = frameStart.duration(to:.now)
                if mode == .repeatRegion {
                    guard let rect = RegionEditor.repeatBox(on:id,image:frame), let clipped = frame.cropping(to:rect) else {
                        if restoreOnCancel { self.showControls() }
                        throw NSError(domain:"ShareY",code:3,userInfo:[NSLocalizedDescriptionKey:"Сначала сделайте прямоугольный снимок области на этом мониторе с текущим разрешением."])
                    }
                    if restoreOnCancel { self.controls?.close() }
                    try await self.export(clipped,region:true,preferences:preferences,screen:screen)
                    return
                }
                image = frame
            }
            if mode == .region || mode == .text || isolated {
                guard let screen else { throw CaptureFailure.displayUnavailable }
                var settings = preferences
                if mode == .text {
                    settings[QUICK] = 1
                    settings[FRAME_RATIO] = 0
                }
                if mode != .region {
                    settings[EXPORT_SCALE] = 100
                    settings[DETECT] = 0
                }
                let targets = settings[DETECT] == 1 ? RegionPicker.targets(on: screen, image: image) : []
                let overlay = RegionEditor(image: image, screen: screen, preferences: settings,
                                           forceEdit: edit, targets: targets, isolatedWindow: isolated, retina:retina)
                if mode != .region { overlay.bar.select(.regionRectangle) }
                self.editor = overlay
                var transfer: ScreenshotClipboard.Transfer?
                let output = await overlay.edit(textOnly:mode == .text) { image, scale in
                    settings[EXPORT_SCALE] = scale
                    transfer = self.beginCopy(image, region: true, preferences: settings)
                }
                self.editor = nil
                if overlay.restoreFailed {
                    throw NSError(domain:"ShareY",code:4,userInfo:[NSLocalizedDescriptionKey:
                        uiString("Не удалось подтвердить возврат окна. Проверьте его положение и размер.")])
                }
                guard let output else {
                    if restoreOnCancel { self.showControls() }
                    return
                }
                if overlay.textOnly {
                    try await self.recognizeSelection(output)
                } else {
                    if restoreOnCancel { self.controls?.close() }
                    try await self.export(output, region: true, preferences: settings, screen: screen, transfer: transfer)
                }
                return
            }
            if restoreOnCancel { self.controls?.close() }
            try await self.export(image, region: false, preferences: preferences, screen: screen)
        }
    }

    private func beginCopy(_ image: CGImage, region: Bool, preferences: Preferences) -> ScreenshotClipboard.Transfer? {
        // Reject an impossible export size before replacing any clipboard item.
        guard preferences[COPY] == 1,
              CaptureFiles.exportSize(image, preferences: preferences, region: region) != nil else { return nil }
        return screenshotClipboard.begin(to: .general) {
            try CaptureFiles.scaled(image, preferences: preferences, region: region)
        }
    }

    private func export(_ image: CGImage, region: Bool, preferences: Preferences, screen: NSScreen? = nil,
                        transfer: ScreenshotClipboard.Transfer? = nil) async throws {
        exporting = true
        defer { exporting = false }
        let pending = transfer ?? beginCopy(image, region: region, preferences: preferences)
        let save = preferences[SAVE] == 1
        let target = save ? Destination.current : nil
        let directory = CaptureFiles.directory
        let application = lastExternalPID.flatMap { NSRunningApplication(processIdentifier:$0)?.localizedName }
        let preview = !BrowserHost.invoked && UserDefaults.standard.bool(forKey:"ShowPreview")
        let attachment = PreviewAttachment()
        let originalSize = CaptureFiles.exportSize(image,preferences:preferences,region:region) == CGSize(width:image.width,height:image.height)
        if preview && originalSize { showPreview(image,file:nil,screen:screen,attachment:attachment) }
        let output: CGImage
        let png: Data?
        let copied: Bool
        if let pending {
            (output, png, copied) = try await screenshotClipboard.finish(pending, timeout:Preferences().clipboardTimeout)
            CaptureTimings.shared.publish = pending.announced
            CaptureTimings.shared.ready = pending.started.duration(to:.now)
            if preview { attachment.remember(png) }
        } else {
            png = nil
            copied = false
            output = try await Task.detached(priority:.userInitiated) {
                try CaptureFiles.scaled(image, preferences:preferences, region:region)
            }.value
        }
        if preview && !originalSize { showPreview(output,file:nil,screen:screen,attachment:attachment) }
        let copyFailed = png != nil && !copied && pending?.superseded != true
        if !save {
            if copyFailed { throw CaptureFailure.clipboardUnavailable }
            if copied && !BrowserHost.invoked { confirm("Снимок скопирован",shot:true) }
            log.notice("Screenshot exported. File: false, clipboard: \(copied)")
            return
        }

        // Serialize publication and history. The next selection may already be
        // open while the previous save is running. Bound retained image data.
        let payload = CaptureFiles.Payload(output,png:png,preferences:preferences)
        let write: @MainActor () async throws -> Void = { [self] in
            let start = ContinuousClock.now
            let url = try await Task.detached(priority:.userInitiated) {
                if let target, target.onlyRemote {
                    return try CaptureFiles.save(payload, preferences:preferences,
                                                 in:Delivery.pending(target), pending:true)
                }
                return try CaptureFiles.save(payload,preferences:preferences,in:directory,application:application)
            }.value
            CaptureTimings.shared.save = start.duration(to:.now)
            if target?.onlyRemote != true {
                attachment.file = url
                sessionScreenshot = url
                rememberFile(url,forKey:screenshotKey)
                await CaptureLedger.shared.note(url,application:application)
            }
            if let target {
                if !target.onlyRemote { try await Task.detached { try Delivery.stage(url,for:target) }.value }
                if BrowserHost.invoked { await Delivery.shared.retry() }
                else { Task { await Delivery.shared.retry() } }
            }
            if copyFailed { throw CaptureFailure.clipboardUnavailable }
            log.notice("Screenshot exported. File: true, clipboard: \(copied)")
            guard !BrowserHost.invoked else { return }
            if target != nil { confirm("Снимок добавлен в очередь",shot:true) }
            else { confirm(copied ? "Снимок сохранён и скопирован" : "Снимок сохранён",shot:true) }
        }
        if BrowserHost.invoked { try await write(); return }
        if pendingSaves >= 2 { _ = await saveTail?.value }
        let previous = saveTail
        pendingSaves += 1
        saveTail = Task { [self] in
            _ = await previous?.value
            do { try await write() } catch { saveErrors.append(error) }
            pendingSaves -= 1
            if pendingSaves == 0 {
                saveTail = nil
                presentSaveErrors()
                if waitingToQuit && recording == nil {
                    waitingToQuit = false
                    NSApp.reply(toApplicationShouldTerminate:true)
                }
            }
            return attachment.file
        }
    }

    private func presentSaveErrors() {
        guard !busy else { return }
        while !saveErrors.isEmpty { showError(saveErrors.removeFirst()) }
    }

    private func showPreview(_ image:CGImage,file:URL?,pinned:Bool = false,screen:NSScreen? = nil,
                             attachment:PreviewAttachment = PreviewAttachment()) {
        for panel in previews { panel.dismissTransient() }
        guard previews.count < 6 else { return }
        let preview = ShotPreview(image:image,file:file,pinned:pinned,screen:screen,
                                  avoiding:previews.map(\.frame),attachment:attachment) { [weak self] command in
            guard let self, self.recording == nil,command != .close else { return }
            let action: @MainActor () async throws -> Void = {
                let cached = attachment.png
                switch command {
                case .copy:
                    let transfer = self.screenshotClipboard.begin(to: .general,cached:cached) { image }
                    guard try await self.screenshotClipboard.finish(transfer, timeout: Preferences().clipboardTimeout).copied
                    else { throw CaptureFailure.clipboardUnavailable }
                    self.confirm("Снимок скопирован")
                case .save:
                    let panel = NSSavePanel()
                    panel.allowedContentTypes = [.png]
                    panel.nameFieldStringValue = "ShareY.png"
                    guard panel.runModal() == .OK,let url = panel.url else { return }
                    try await Task.detached { try (cached ?? CaptureFiles.encodePNG(image)).write(to:url,options:.atomic) }.value
                case .edit: try await self.annotate(image,preferences:Preferences())
                case .text:
                    try await self.recognizeSelection(image)
                case .trash:
                    guard let file = attachment.file else { return }
                    let alert = NSAlert()
                    alert.messageText = "Переместить «\(file.lastPathComponent)» в Корзину?"
                    alert.addButton(withTitle:"Отмена")
                    alert.addButton(withTitle:"В Корзину")
                    if alert.runModal() == .alertSecondButtonReturn {
                        try FileManager.default.trashItem(at:file,resultingItemURL:nil)
                    }
                default: break
                }
            }
            if self.exporting && self.busy { self.afterExport = { self.run(action) } }
            else if !self.busy { self.run(action) }
        }
        preview.canPerform = { [weak self] in
            guard let self else { return false }
            return self.recording == nil && (!self.busy || (self.exporting && self.afterExport == nil))
        }
        preview.onDismiss = { [weak self,weak preview] in self?.previews.removeAll { $0 === preview } }
        previews.append(preview)
        preview.present()
    }

    @objc private func showInterrupted() {
        NSWorkspace.shared.activateFileViewerSelecting(interruptedFiles)
        interruptedFiles.removeAll()
        refreshControls()
    }

    private func updateRecordingIndicator() {
        guard let recording else { return }
        let text = recording.indicator
        if controls?.state.stopping != recording.isStopping { controls?.state.stopping = recording.isStopping }
        let status = recording.isStopping ? text : uiString("Запись") + " · " + text
        if let button = statusItem.button, button.title != text {
            button.imagePosition = .imageLeading
            button.font = .monospacedDigitSystemFont(ofSize:12,weight:.medium)
            button.title = text
            button.toolTip = "ShareY · " + status
        }
        if let controls, controls.isVisible, controls.state.status != status { controls.state.status = status }
    }

    @objc private func toggleRecording() {
        if recording != nil { stopRecording() } else { startRecording(regionOnly: true) }
    }

    @objc private func recordDisplay() { startRecording(regionOnly: false) }
    @objc private func recordDisplayGIF() { startRecording(regionOnly: false, gif: true) }
    @objc private func toggleGIF() {
        if recording != nil { stopRecording() } else { startRecording(regionOnly: true, gif: true) }
    }
    @objc private func pauseRecording() {
        recording?.togglePause()
        updateRecordingIndicator()
    }
    @objc private func discardRecording() { stopRecording(discard: true) }

    private func startRecording(regionOnly: Bool, gif: Bool = false) {
        guard !busy, recording == nil else { return }
        let screen = ScreenCapture.display(under: NSEvent.mouseLocation)
        run {
            guard self.requestScreenPermission() else { return }
            let restoreOnCancel = self.controls?.isVisible == true
            self.controls?.orderOut(nil)
            guard let screen, let id = ScreenCapture.displayID(for: screen) else {
                throw CaptureFailure.displayUnavailable
            }
            let region = regionOnly ? await self.picker.selectRecording(on: screen) : nil
            guard !regionOnly || region != nil else {
                if restoreOnCancel { self.showControls() }
                return
            }
            let filter = try await ScreenCapture.displayFilter(for: id)
            let preset = UserDefaults.standard.object(forKey: gif ? "GIFPreset" : "MP4Preset") as? Int ?? 1
            if restoreOnCancel { self.controls?.close() }
            let options = RecordingOptions(gif: gif, preset:preset,cursor:Preferences()[CURSOR] == 1,settings:.standard)
            let url = try await Task.detached(priority: .userInitiated) {
                try CaptureFiles.makeURL(extension: gif ? "gif" : "mp4")
            }.value
            let recording = MovieSession(destination: url, options: options) { [weak self] in self?.recordingFinished($0) }
            self.recording = recording
            await recording.start(filter: filter, region: region)
            if self.recording != nil {
                self.statusItem.button?.image = self.statusIcon("record.circle.fill")
                self.recordingTicker = Task { [weak self] in
                    while !Task.isCancelled {
                        self?.updateRecordingIndicator()
                        do { try await Task.sleep(for:.seconds(1)) } catch { return }
                    }
                }
            }
        }
    }

    private func stopRecording(discard: Bool = false) {
        guard !busy, let recording, !recording.isStopping else { return }
        recording.stop(discard: discard)
        updateRecordingIndicator()
        refreshControls()
    }

    private func recordingFinished(_ result: Result<URL, any Error>) {
        recording = nil
        recordingTicker?.cancel()
        recordingTicker = nil
        statusItem.button?.title = ""
        statusItem.button?.image = statusIcon("camera.viewfinder")
        statusItem.button?.toolTip = "ShareY"
        switch result {
        case .success(let url):
            rememberFile(url, forKey: recordingKey)
            confirm("Запись сохранена")
        case .failure(let error):
            refreshControls()
            if error is CancellationError { confirm("Запись отменена") } else { showError(error) }
        }
        if waitingToQuit && pendingSaves == 0 {
            waitingToQuit = false
            NSApp.reply(toApplicationShouldTerminate: true)
        }
    }

    @objc private func copyText() {
        if let saveTail {
            guard !busy, recording == nil else { return }
            run {
                let sequence = NSPasteboard.general.changeCount
                guard let url = await saveTail.value else { return }
                try await self.recognizeFile(url,sequence:sequence)
            }
            return
        }
        guard let url = ocrSource else { return }
        recognize(url)
    }

    private func recognize(_ url: URL) {
        guard !busy, recording == nil else { return }
        run { try await self.recognizeFile(url,sequence:NSPasteboard.general.changeCount) }
    }

    private func recognizeFile(_ url:URL, sequence:Int) async throws {
        let text = try await Task.detached(priority: .userInitiated) {
            try CaptureFiles.recognizeText(in:url)
        }.value
        try OcrClipboard.write(text,expected:sequence)
        confirm("Текст скопирован")
    }

    private func recognizeSelection(_ image: CGImage) async throws {
        let sequence = NSPasteboard.general.changeCount
        let text = try await Task.detached(priority:.userInitiated) {
            try CaptureFiles.recognize(VNImageRequestHandler(cgImage:image))
        }.value
        try OcrClipboard.write(text, expected:sequence)
        confirm("Текст скопирован")
    }

    private func existingFile(for key: String) -> URL? {
        guard Preferences()[HISTORY_ON] == 1, let path = UserDefaults.standard.string(forKey: key),
              FileManager.default.fileExists(atPath: path) else { return nil }
        return URL(fileURLWithPath: path)
    }

    @objc private func openScreenshot() {
        guard let url = lastScreenshot else { return }
        if let preview = NSWorkspace.shared.urlForApplication(withBundleIdentifier: "com.apple.Preview") {
            NSWorkspace.shared.open(
                [url], withApplicationAt: preview,
                configuration: NSWorkspace.OpenConfiguration(), completionHandler: nil
            )
        } else {
            NSWorkspace.shared.open(url)
        }
    }

    @objc private func openRecording() {
        if let url = lastRecording { NSWorkspace.shared.open(url) }
    }

    @objc private func openFolder() {
        do {
            let directory = CaptureFiles.directory
            try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
            NSWorkspace.shared.open(directory)
        } catch {
            showError(error)
        }
    }

    @objc private func quit() { NSApp.terminate(nil) }

    private func run(_ operation: @escaping @MainActor () async throws -> Void) {
        if message != nil { resetFeedback() }
        busy = true
        Task {
            defer {
                busy = false
                presentSaveErrors()
                let next = afterExport
                afterExport = nil
                if !waitingToQuit { next?() }
            }
            do { try await operation() } catch { showError(error) }
        }
    }

    private func requestScreenPermission() -> Bool {
        if screenAccess() { return true }
        if !hasRequestedPermission {
            // The system prompt already includes a link to Settings. Never stack a second alert.
            hasRequestedPermission = true
            if CGRequestScreenCaptureAccess() { return true }
            if controls?.isVisible != true { showControls() }
            refreshControls()
        } else if let url = URL(string: "x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture") {
            NSWorkspace.shared.open(url)
        }
        return false
    }

    private func showError(_ error: any Error) {
        log.error("Operation failed: \((error as NSError).domain, privacy: .public) \((error as NSError).code)")
        let alert = NSAlert()
        alert.messageText = "ShareY"
        alert.informativeText = error.localizedDescription
        alert.alertStyle = .warning
        NSApp.activate()
        alert.runModal()
    }

    private func statusIcon(_ name: String) -> NSImage? {
        let image = NSImage(systemSymbolName: name, accessibilityDescription: "ShareY")
        image?.isTemplate = true
        return image
    }
}
