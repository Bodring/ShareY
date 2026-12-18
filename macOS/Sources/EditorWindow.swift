import AppKit

private final class EditorButton: NSButton {
    var pixelGrid = false
    override func becomeFirstResponder() -> Bool {
        focusRingType = .none
        let accepted = super.becomeFirstResponder()
        needsDisplay = true
        return accepted
    }

    override func resignFirstResponder() -> Bool {
        let resigned = super.resignFirstResponder()
        needsDisplay = true
        return resigned
    }

    override func draw(_ dirtyRect: NSRect) {
        let context = NSGraphicsContext.current
        let interpolation = context?.imageInterpolation
        if pixelGrid { context?.imageInterpolation = NSImageInterpolation.none }
        defer { if pixelGrid, let interpolation { context?.imageInterpolation = interpolation } }
        super.draw(dirtyRect)
        if window?.firstResponder === self {
            NSColor.controlAccentColor.withAlphaComponent(0.22).setFill()
            NSBezierPath(roundedRect: bounds.insetBy(dx: 1, dy: 1), xRadius: 6, yRadius: 6).fill()
        }
    }
}

@MainActor
final class EditorWindow: NSWindow, NSWindowDelegate {
    private let canvas: MarkCanvas
    private let tools = NSStackView()
    private let visibleTools = ToolbarOrder().visible
    private let instruction = NSTextField(labelWithString: "")
    private var completion: ((CGImage?) -> Void)?

    private let exportFilter: Int
    private(set) var remainingScale = 100

    init(image: CGImage, marks:[Mark] = [], percent:Int = 100, filter:Int = 0) {
        exportFilter = filter
        canvas = MarkCanvas(image)
        canvas.exportScale = percent
        let frame = NSScreen.main?.visibleFrame ?? CGRect(x: 0, y: 0, width: 1100, height: 800)
        super.init(contentRect: CGRect(x: 0, y: 0, width: min(1080, frame.width * 0.90),
                                       height: min(730, frame.height * 0.86)),
                   styleMask: [.titled, .closable, .resizable], backing: .buffered, defer: false)
        delegate = self
        title = "Разметка · \(image.width) × \(image.height)"
        isReleasedWhenClosed = false
        isRestorable = false
        acceptsMouseMovedEvents = true
        minSize = NSSize(width: 630, height: 365)
        let root = NSStackView()
        root.orientation = .vertical
        root.edgeInsets = NSEdgeInsets(top: 12, left: 14, bottom: 14, right: 14)
        root.alignment = .leading
        root.spacing = 10
        contentView = root
        tools.spacing = 2
        let iconStyle = IconPack.editorStyle
        for (index, tool) in visibleTools.enumerated() {
            let button = EditorButton(title: tool.title, target: self, action: #selector(changeTool(_:)))
            button.tag = index
            button.toolTip = tool.title
            button.setAccessibilityLabel(tool.title)
            if let (artwork,pack) = ShareIcons.glyph(tool.asset,style:iconStyle),
               let icon = artwork.copy() as? NSImage {
                button.pixelGrid = pack.usesPixelGrid
                let side: CGFloat = button.pixelGrid ? 16 : 18
                icon.size = ShareIcons.fittedSize(icon,inside:side)
                button.image = icon
                button.imagePosition = .imageOnly
            } else {
                button.title = String(index + 1)
            }
            button.bezelStyle = .regularSquare
            button.widthAnchor.constraint(equalToConstant: 31).isActive = true
            button.heightAnchor.constraint(equalToConstant: 30).isActive = true
            tools.addArrangedSubview(button)
        }
        tools.frame = NSRect(origin: .zero, size: tools.fittingSize)
        let strip = NSScrollView()
        strip.documentView = tools
        strip.hasHorizontalScroller = true
        strip.autohidesScrollers = true
        strip.drawsBackground = false
        strip.heightAnchor.constraint(equalToConstant: 44).isActive = true
        let well = NSColorWell()
        well.color = canvas.ink
        well.target = self
        well.action = #selector(changeColor(_:))
        well.widthAnchor.constraint(equalToConstant: 46).isActive = true
        let width = NSSlider(value: canvas.weight, minValue: 1, maxValue: 25, target: self, action: #selector(changeWidth(_:)))
        width.widthAnchor.constraint(equalToConstant: 90).isActive = true
        width.toolTip = "Толщина линии и сила эффекта"
        let undo = EditorButton(title: "Отменить", target: canvas, action: #selector(MarkCanvas.undoMark))
        let redo = EditorButton(title: "Повторить", target: canvas, action: #selector(MarkCanvas.redoMark))
        let done = EditorButton(title: "Готово", target: self, action: #selector(accept))
        done.keyEquivalent = "\r"
        done.keyEquivalentModifierMask = [.command]
        let project = EditorButton(title:"Проект…",target:canvas,action:#selector(MarkCanvas.saveProject))
        let footer = NSStackView(views: [well, width, undo, redo, project, NSView(), done])
        canvas.loadMarks(marks)
        instruction.font = .systemFont(ofSize: 12)
        instruction.lineBreakMode = .byTruncatingTail
        instruction.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)
        for row in [strip, instruction, canvas, footer] {
            root.addArrangedSubview(row)
            row.widthAnchor.constraint(equalTo: root.widthAnchor, constant: -28).isActive = true
        }
        canvas.swatchChanged = { [weak well] in well?.color = $0 }
        canvas.selectTool = { [weak self] in self?.select($0) }
        canvas.finish = { [weak self] in self?.accept() }
        select(visibleTools.contains(.arrow) ? .arrow : (visibleTools.first ?? .regionRectangle))
        center()
    }

    func edit() async -> CGImage? {
        await withCheckedContinuation { continuation in
            completion = { continuation.resume(returning: $0) }
            makeKeyAndOrderFront(nil)
            NSApp.activate()
            makeFirstResponder(canvas)
        }
    }

    func windowWillClose(_ notification: Notification) {
        completion?(nil)
        completion = nil
    }

    private func select(_ tool: Tool) {
        canvas.tool = tool
        for case let button as NSButton in tools.arrangedSubviews {
            button.state = visibleTools[button.tag] == tool ? .on : .off
            if button.state == .on { canvas.anchorButton = button }
        }
        canvas.positionInspector()
        instruction.stringValue = tool == .clone
            ? "Штамп · Щёлкните по образцу, затем выделите место вставки. Ctrl + щелчок меняет образец."
            : "\(tool.title)    ·    V — выбрать    A — стрелка    T — текст    ⌘Z — отменить    Esc — закрыть"
        makeFirstResponder(canvas)
    }

    @objc private func changeTool(_ button: NSButton) { select(visibleTools[button.tag]) }
    @objc private func changeColor(_ well: NSColorWell) { canvas.changeDrawing(color: well.color) }
    @objc private func changeWidth(_ slider: NSSlider) { canvas.changeDrawing(width: slider.doubleValue) }

    @objc private func accept() {
        do {
            let output = try canvas.renderExport(percent:canvas.exportScale,filter:exportFilter)
            remainingScale = output.remainingScale
            completion?(output.image)
            completion = nil
            close()
        } catch { presentError(error) }
    }
}
