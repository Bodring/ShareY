import SwiftUI

enum SectionID: String, CaseIterable {
    case gallery = "Галерея", capture = "Захват", record = "Запись экрана"
    case general = "Общие", region = "Захват области", toolbar = "Панель редактора"
    case after = "После захвата", keys = "Горячие клавиши", files = "Файлы и папки"
    case format = "Формат и качество", video = "Видео и GIF", appearance = "Внешний вид"
    case search = "Поиск настроек", about = "О программе"

    var title: String { uiString(rawValue) }

    var icon: String {
        switch self {
        case .gallery: "recent"
        case .capture: "capture"
        case .record: "record"
        case .general: "settings"
        case .region: "region"
        case .toolbar: "tool-freehand"
        case .after: "after-capture"
        case .keys: "shortcuts"
        case .files: "folder-settings"
        case .format: "format"
        case .video: "record-gif"
        case .appearance: "appearance"
        case .search: "tool-magnify"
        case .about: "info"
        }
    }

    var keywords: String {
        switch self {
        case .capture: "снимок монитор окно PDF текст OCR прокрутка несколько проект повтор"
        case .region: "выделение быстрое сохранение мышь лупа сетка пикселей увеличение пропорции задержка таймер уведомления HDR направляющие привязка галочка крестик панель"
        case .toolbar: "скругление контраст инструменты разметка " + Tool.ordered.map(\.title).joined(separator: " ")
        case .general: "профиль запуск меню история расширение браузер импорт экспорт INI"
        case .after: "миниатюра превью предпросмотр угол быстрые действия закрепить копировать буфер обмена таймер очистка очищать удалять снимок сохранять облако сервер NAS WebDAV отправка"
        case .keys: "сочетания клавиатура конфликт системные клавиши macOS"
        case .files: "имена дата время разделитель очистка корзина"
        case .format: "PNG JPEG порог масштаб Retina HiDPI цвет пипетка"
        case .video: "MP4 частота размер звук микрофон битрейт кодек HEVC FPS ширина"
        case .appearance: "шрифт компактное плотность акцент импорт экспорт тема единый фон окна шапка шапки заголовок разделитель macOS радиус углы скругление палитра тема значки иконки набор SVG PNG Apple Classic Optics Retro 16 Pixelarticons HackerNoon светлый тёмный"
        default: rawValue
        }
    }
}

@MainActor
final class WorkspaceState: ObservableObject {
    @Published private(set) var page: SectionID = .capture
    @Published private(set) var back: [SectionID] = []
    @Published private(set) var forward: [SectionID] = []
    @Published var keyboardNavigation = false
    @Published var headerHeight: CGFloat = 52
    @Published var headerLeading: CGFloat = 94
    @Published var minimumContentSize = ControlWindow.preferredMinimum
    @Published var collapsed = false
    @Published var expandNarrow = false
    @Published var status = "ShareY"
    @Published var busy = false
    @Published var recording: Hotkey?
    @Published var stopping = false
    @Published var canReadText = false
    @Published var retinaAvailable = false
    @Published var hasAccess = true
    @Published var requested = false
    @Published var conflicts: [Hotkey] = []
    @Published var files: [URL] = []
    @Published var preferences = Preferences()
    weak var window: ControlWindow?

    func go(_ destination: SectionID) {
        guard page != destination, destination != .gallery || preferences[HISTORY_ON] == 1 else { return }
        back.append(page)
        if back.count > 64 { back.removeFirst() }
        forward.removeAll()
        page = destination
    }

    func navigate(backwards: Bool) {
        if backwards, let previous = back.popLast() {
            forward.append(page)
            page = previous
        } else if !backwards, let next = forward.popLast() {
            back.append(page)
            page = next
        }
    }

    func changed() {
        preferences = Preferences()
        if preferences[HISTORY_ON] == 0 {
            if page == .gallery { page = .capture }
            back.removeAll { $0 == .gallery }
            forward.removeAll { $0 == .gallery }
        }
        window?.settingsChanged?()
    }

    func enabled(_ key: Hotkey) -> Bool {
        !busy && !stopping && (recording == nil || recording == key) && (key != .ocr || canReadText)
    }
}

final class ControlWindow: NSWindow, NSWindowDelegate {
    static let startHiddenKey = "StartInMenuBar"
    // All window sizes and visibleFrame are in points, regardless of backing scale.
    static let preferredMinimum = CGSize(width: 700, height: 520)

    static func minimumContentSize(for available: CGSize) -> CGSize {
        CGSize(width: min(preferredMinimum.width, available.width.rounded(.down)),
               height: min(preferredMinimum.height, available.height.rounded(.down)))
    }
    let state = WorkspaceState()
    var onClose: (() -> Void)?
    var captureDisplay: ((NSScreen,Bool)->Void)?
    var collect: ((Bool)->Void)?
    var pin: ((URL)->Void)?
    var showPreviewExample: (() -> Void)?
    var openProject: (()->Void)?
    var performCommand: ((Hotkey) -> Void)?
    var captureText: (() -> Void)?
    var captureWindowRegion: (() -> Void)?
    var captureRetinaRegion: (() -> Void)?
    var retryKeys: (() -> Void)?
    var requestAccess: (() -> Void)?
    var showFolder: (() -> Void)?
    var settingsChanged: (() -> Void)?
    var showRecent: ((URL) -> Void)?
    var edit: ((URL) -> Void)?
    var recognize: ((URL) -> Void)?
    var pdf: (() -> Void)?
    var fullRecording: ((Bool) -> Void)?
    var discard: (() -> Void)?
    var forceEdit: (() -> Void)?

    init() {
        let available = NSScreen.main?.visibleFrame.size ?? CGSize(width: 1280, height: 800)
        let minimum = Self.minimumContentSize(for: available)
        let size = CGSize(width: max(minimum.width, min(1130, available.width * 0.93)),
                          height: max(minimum.height, min(805, available.height * 0.94)))
        super.init(contentRect: CGRect(origin: .zero, size: size),
                   styleMask: [.titled, .closable, .miniaturizable, .resizable, .fullSizeContentView],
                   backing: .buffered, defer: false)
        title = "ShareY"
        titleVisibility = .hidden
        titlebarAppearsTransparent = true
        titlebarSeparatorStyle = .none
        // Ask AppKit for the native unified traffic-light placement. The
        // SwiftUI controls stay in the full-size content underneath.
        let bar = NSToolbar(identifier: "ShareYWorkspaceToolbar")
        bar.displayMode = .iconOnly
        bar.allowsUserCustomization = false
        toolbar = bar
        toolbarStyle = .unified
        isReleasedWhenClosed = false
        isRestorable = false
        collectionBehavior = [.moveToActiveSpace, .fullScreenAuxiliary]
        state.window = self
        delegate = self
        state.minimumContentSize = minimum
        let host = NSHostingView(rootView: WorkspaceView(model: state))
        // An unconstrained hosting view resets NSWindow.minSize after first layout.
        host.sizingOptions = [.minSize]
        // The full-size content already includes ShareY's title bar.
        host.safeAreaRegions = []
        contentView = host
        contentMinSize = minimum
        setContentSize(size)
        center()
        setFrameAutosaveName("ShareYWorkspace")
        updateSizeLimits()
    }

    func windowDidBecomeKey(_ notification: Notification) { alignHeader() }
    func windowDidExitFullScreen(_ notification: Notification) { alignHeader() }

    private func alignHeader() {
        guard let view = contentView, !styleMask.contains(.fullScreen),
              let zoom = standardWindowButton(.zoomButton), zoom.window === self else { return }
        let frame = zoom.convert(zoom.bounds, to: view)
        let y = view.isFlipped ? frame.midY - view.bounds.minY : view.bounds.maxY - frame.midY
        guard (12...40).contains(y) else { return }
        let height = (2 * y).rounded()
        let leading = ceil(frame.maxX) + 15
        if state.headerHeight != height { state.headerHeight = height }
        if state.headerLeading != leading { state.headerLeading = leading }
    }

    func windowDidChangeScreen(_ notification: Notification) {
        alignHeader()
        // Moving across displays should not snap a straddling window to one side.
        updateSizeLimits(fitToScreen: false)
    }

    func updateSizeLimits(fitToScreen: Bool = true) {
        guard contentView != nil, let display = screen ?? NSScreen.main else { return }
        let bounds = display.visibleFrame
        let minimum = Self.minimumContentSize(for: bounds.size)
        if state.minimumContentSize != minimum { state.minimumContentSize = minimum }
        if contentMinSize != minimum { contentMinSize = minimum }
        guard !styleMask.contains(.fullScreen),
              fitToScreen || frame.width < minimum.width || frame.height < minimum.height else { return }
        let restored = Self.fittingFrame(frame, in: bounds, minimum: minimum)
        if restored != frame { setFrame(restored, display: true) }
    }

    static func fittingFrame(_ frame: CGRect, in bounds: CGRect, minimum: CGSize) -> CGRect {
        let width = min(bounds.width, max(frame.width, minimum.width))
        let height = min(bounds.height, max(frame.height, minimum.height))
        // Keep the top-left corner when correcting an old saved size.
        let x = max(bounds.minX, min(frame.minX, bounds.maxX - width))
        let y = max(bounds.minY, min(frame.maxY - height, bounds.maxY - height))
        return CGRect(x: x, y: y, width: width, height: height)
    }

    func windowWillClose(_ notification: Notification) {
        // A closing window can outlive its animation. Drop the SwiftUI tree immediately.
        contentView = nil
        if UserDefaults.standard.integer(forKey:"IconStyle") == IconPack.custom.id { ShareIcons.clearCache() }
        onClose?()
    }

    func update(busy: Bool, recording: Bool, stopping: Bool, canReadText: Bool, unavailable: [Hotkey],
                hasAccess: Bool, requested: Bool, message: String?, files: [URL], gif: Bool) {
        state.busy = busy
        state.recording = recording ? (gif ? .gif : .recording) : nil
        state.stopping = stopping
        state.canReadText = canReadText
        state.conflicts = unavailable
        state.hasAccess = hasAccess
        state.requested = requested
        state.files = files
        if stopping { state.status = "Сохранение записи…" }
        else if recording { state.status = "Идёт запись" }
        else if busy { state.status = "Обработка…" }
        else if let message { state.status = message }
        else if !hasAccess { state.status = "Нужен доступ к экрану" }
        else if !unavailable.isEmpty { state.status = "Заняты сочетания" }
        else { state.status = "Готов к захвату" }
    }

    override func sendEvent(_ event: NSEvent) {
        if event.type == .keyDown, event.keyCode == 48, !state.keyboardNavigation {
            state.keyboardNavigation = true
        } else if state.keyboardNavigation && (event.type == .leftMouseDown || event.type == .rightMouseDown) {
            state.keyboardNavigation = false
        }
        if event.type == .leftMouseDown, let responder = firstResponder, responder !== self {
            // Let the clicked control take focus normally. Keep the live field editor
            // for clicks inside its field so selection, dragging and IME keep working.
            let editor = responder as? NSTextView
            let field = editor?.delegate as? NSTextField
            let target: NSView? = (field as NSView?) ?? editor
            let inside = target.map { $0.bounds.contains($0.convert(event.locationInWindow, from: nil)) }
            if inside != true {
                makeFirstResponder(nil)
            }
        }
        super.sendEvent(event)
    }

    override func performKeyEquivalent(with event: NSEvent) -> Bool {
        if event.modifierFlags.intersection(.deviceIndependentFlagsMask) == .command {
            switch event.keyCode {
            case 3: state.go(.search); return true
            case 43: state.go(.general); return true
            case 33: state.navigate(backwards: true); return true
            case 30: state.navigate(backwards: false); return true
            default: break
            }
        }
        return super.performKeyEquivalent(with: event)
    }
}
