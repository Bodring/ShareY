import AppKit

private final class BarButton: NSButton {
    var active = false { didSet { needsDisplay = true } }
    var swatch: NSColor?
    var caption = ""
    var radius: CGFloat = 7
    var backdrop: NSColor?
    var focused = false { didSet { needsDisplay = true } }
    override func rightMouseDown(with event: NSEvent) { superview?.rightMouseDown(with: event) }
    private var hover = false { didSet { needsDisplay = true } }
    private var area: NSTrackingArea?

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        if let area { removeTrackingArea(area) }
        let tracking = NSTrackingArea(rect: .zero, options: [.activeAlways, .mouseEnteredAndExited, .inVisibleRect],
                                     owner: self)
        addTrackingArea(tracking)
        area = tracking
    }

    override func mouseEntered(with event: NSEvent) { hover = true }
    override func mouseExited(with event: NSEvent) { hover = false }
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
    override func draw(_ dirtyRect: NSRect) {
        let background = NSBezierPath(roundedRect: bounds.insetBy(dx: 1, dy: 1), xRadius: radius, yRadius: radius)
        if active || hover || isHighlighted || !caption.isEmpty {
            let tint = NSColor(srgbRed: 0.24, green: 0.7, blue: 0.99, alpha: 1)
            (active ? tint : NSColor.white.withAlphaComponent(isHighlighted ? 0.24 : hover ? 0.15 : 0.065)).setFill()
            background.fill()
        }
        if focused {
            NSColor.white.withAlphaComponent(active ? 0.32 : 0.22).setFill()
            background.fill()
        }
        if let swatch {
            let dot = NSBezierPath(ovalIn: CGRect(x: bounds.midX - 8, y: bounds.midY - 8, width: 16, height: 16))
            swatch.setFill()
            dot.fill()
            NSColor.white.withAlphaComponent(0.8).setStroke()
            dot.stroke()
        } else if let image {
            let size = min(20, bounds.width - 8)
            let rect = CGRect(x: bounds.midX - size/2, y: bounds.midY - size/2, width: size, height: size)
            if let backdrop, !active && !isHighlighted {
                backdrop.setFill()
                NSBezierPath(roundedRect:rect.insetBy(dx:-3,dy:-3),xRadius:radius,yRadius:radius).fill()
            }
            image.draw(in: rect, from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true, hints: nil)
        } else {
            let label = NSAttributedString(string: caption.isEmpty ? title : caption, attributes: [
                .font: NSFont.systemFont(ofSize: caption.isEmpty ? 18 : 12, weight: .medium),
                .foregroundColor: NSColor.white
            ])
            label.draw(at: CGPoint(x: bounds.midX - label.size().width/2, y: bounds.midY - label.size().height/2))
        }
    }
}

final class CaptureBar: NSView {
    private let canvas: MarkCanvas
    private var order = ToolbarOrder()
    private(set) var visibleTools = [Tool]()
    private let scales = [100,150,200,300,400,500,600,700,800]
    private var wheelDelta: CGFloat = 0
    private var keyboardIndex: Int?
    private var topInset: CGFloat = 18
    private var buttons: [BarButton] = []
    private var specials: [BarButton] = []
    private var dragOrigin: CGPoint?
    private var userPosition: CGPoint?
    var onAccept: (() -> Void)?
    var onCancel: (() -> Void)?
    private(set) var exportScale: Int
    private let iconStyle = IconPack.editorStyle
    private let preferences = Preferences()

    // Only inspect coloured bitmaps once per button. Template icons
    // already use the light foreground of the dark capture panel.
    static func contrastBackdrop(_ image: NSImage) -> NSColor? {
        guard !image.isTemplate,
              let cg = image.cgImage(forProposedRect:nil,context:nil,hints:nil),
              let context = CGContext(data:nil,width:20,height:20,bitsPerComponent:8,bytesPerRow:80,
                    space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGBitmapInfo.byteOrder32Little.rawValue |
                        CGImageAlphaInfo.premultipliedFirst.rawValue),
              let pixels = context.data?.assumingMemoryBound(to:UInt8.self) else { return nil }
        context.draw(cg,in:CGRect(x:0,y:0,width:20,height:20))
        let plate = syToolbarPlate(pixels,400,28)
        guard plate != 0 else { return nil }
        return (plate < 0 ? NSColor.black : NSColor.white).withAlphaComponent(0.48)
    }

    private let colors: [NSColor] = [.systemRed, .systemOrange, .systemYellow, .systemGreen, .cyan,
                                      .systemBlue, .systemPurple, .systemPink, .white, .black]

    init(canvas: MarkCanvas, scale: Int) {
        self.canvas = canvas
        exportScale = scale
        super.init(frame: .zero)
        wantsLayer = true
        layer?.cornerRadius = preferences.corner(11,toolbar:true)
        layer?.backgroundColor = NSColor(srgbRed: 0.105, green: 0.108, blue: 0.13, alpha: 0.99).cgColor
        layer?.borderWidth = 1
        layer?.borderColor = NSColor.white.withAlphaComponent(0.17).cgColor
        appearance = NSAppearance(named: .darkAqua)
        toolTip = "Перетащите панель за точки"
        rebuildTools()
        canvas.toolbarKey = { [weak self] in self?.handleKey($0) ?? false }
        canvas.clearBarFocus = { [weak self] in self?.focus(nil) }
        specials = [
            makeButton("Цвет и толщина", icon: "", fallback: "", action: #selector(styleMenu(_:))),
            makeButton("Отменить · ⌘Z", icon: "undo", fallback: "↶", action: #selector(undo)),
            makeButton("Повторить · ⇧⌘Z", icon: "redo", fallback: "↷", action: #selector(redo)),
            makeButton("Масштаб экспорта", icon: "", fallback: "", action: #selector(scaleMenu(_:))),
            makeButton("Готово · Enter", icon: "check", fallback: "✓", action: #selector(accept)),
            makeButton("Отмена · Esc", icon: "close", fallback: "×", action: #selector(cancel))
        ]
        specials[0].swatch = canvas.ink
        canvas.swatchChanged = { [weak self] color in
            self?.specials[0].swatch = color
            self?.specials[0].needsDisplay = true
        }
        updateScale()
        canvas.selectTool = { [weak self] in self?.select($0) }
        canvas.finish = { [weak self] in self?.accept() }
        canvas.cancel = { [weak self] in self?.cancel() }
    }

    required init?(coder: NSCoder) { nil }

    private func makeButton(_ label: String, icon: String, fallback: String, action: Selector) -> BarButton {
        let button = BarButton(title: fallback, target: self, action: action)
        button.radius = preferences.corner(7,toolbar:true)
        button.isBordered = false
        button.focusRingType = .none
        button.refusesFirstResponder = true
        button.toolTip = label
        button.setAccessibilityLabel(label)
        if !icon.isEmpty, let image = ShareIcons.image(icon, style: iconStyle) {
            if iconStyle == IconPack.apple.id || iconStyle == IconPack.custom.id && image.isTemplate {
                let palette: [NSColor] = icon == "tool-emoji" ? [.white, .darkGray] : [.white]
                button.image = image.withSymbolConfiguration(.init(paletteColors: palette)) ?? image
            } else {
                button.image = image
                if preferences.toolbarContrast && icon.hasPrefix("tool-") {
                    button.backdrop = Self.contrastBackdrop(image)
                }
            }
        }
        addSubview(button)
        return button
    }

    private func rebuildTools() {
        focus(nil)
        buttons.forEach { $0.removeFromSuperview() }
        buttons.removeAll()
        visibleTools = order.visible
        for (index, tool) in visibleTools.enumerated() {
            let button = makeButton(tool.hint, icon: tool.asset, fallback: String(index + 1), action: #selector(pick(_:)))
            button.tag = index
            buttons.append(button)
        }
    }

    func select(_ tool: Tool) {
        focus(nil)
        let tool = tool.crops && !visibleTools.contains(tool) ? visibleTools.first(where: \.crops) ?? tool : tool
        guard let index = visibleTools.firstIndex(of: tool) else { return }
        canvas.anchorButton = buttons[index]
        canvas.tool = tool
        canvas.positionInspector()
        for (index, button) in buttons.enumerated() { button.active = visibleTools[index] == tool }
        window?.makeFirstResponder(canvas)
        window?.invalidateCursorRects(for: canvas)
    }

    // Keep every tool reachable even when the screen is narrow or scaled.
    func arrange(in space: CGRect, top: CGFloat) {
        topInset = top
        let limit = space.width - 42
        let side = min(38, max(28, floor((limit - 44) / CGFloat(buttons.count + specials.count))))
        let all = buttons + specials
        var x: CGFloat = 0, row: CGFloat = 0, widest: CGFloat = 0
        for button in all {
            let w = button == specials[3] ? 72 : side
            if x + w > limit { row += 1; x = 0 }
            button.frame = CGRect(x: 27 + x, y: row * side + 5, width: w, height: side)
            x += w
            widest = max(widest, x)
        }
        let size = CGSize(width: widest + 34, height: (row + 1) * side + 10)
        frame.size = size
        if userPosition == nil, let saved = canvas.styleStore?.array(forKey: "CaptureBarPosition") as? [Double],
           saved.count == 2, saved.allSatisfy({ (0...1).contains($0) }) {
            userPosition = CGPoint(x: saved[0] * max(0,space.width-size.width), y: saved[1] * max(0,space.height-size.height))
        }
        place(userPosition ?? CGPoint(x: floor(space.midX - size.width / 2), y: space.maxY - size.height - top))
    }

    private func place(_ point: CGPoint) {
        guard let box = superview?.bounds else { return }
        setFrameOrigin(CGPoint(x: max(2, min(box.width - bounds.width - 2, point.x)),
                               y: max(2, min(box.height - bounds.height - 2, point.y))))
        canvas.barFrame = frame
    }

    override func draw(_ dirtyRect: NSRect) {
        NSColor.lightGray.setFill()
        for x in [11, 16] {
            for dy in [-5, 0, 5] {
                NSBezierPath(ovalIn: NSRect(x: CGFloat(x), y: bounds.midY + CGFloat(dy) - 1, width: 2, height: 2)).fill()
            }
        }
    }
    override func mouseDown(with event: NSEvent) { dragOrigin = convert(event.locationInWindow, from: nil) }
    override func mouseDragged(with event: NSEvent) {
        guard let dragOrigin else { return }
        let p = event.locationInWindow
        place(CGPoint(x: p.x - dragOrigin.x, y: p.y - dragOrigin.y))
        userPosition = frame.origin
    }
    override func mouseUp(with event: NSEvent) {
        dragOrigin = nil
        if let box = superview?.bounds, let userPosition {
            canvas.styleStore?.set([userPosition.x/max(1,box.width-frame.width),
                                    userPosition.y/max(1,box.height-frame.height)], forKey: "CaptureBarPosition")
        }
    }
    @objc private func pick(_ button: NSButton) { select(visibleTools[button.tag]) }
    @objc private func undo() { canvas.undoMark() }
    @objc private func redo() { canvas.redoMark() }
    @objc private func accept() { onAccept?() }
    @objc private func cancel() { onCancel?() }

    @objc private func styleMenu(_ sender: NSButton) {
        if canvas.showPalette() { return }
        let menu = NSMenu()
        for (i, name) in ["Красный","Оранжевый","Жёлтый","Зелёный","Голубой","Синий","Фиолетовый","Розовый","Белый","Чёрный"].enumerated() {
            let item = menu.addItem(withTitle: name, action: #selector(style(_:)), keyEquivalent: "")
            item.target = self
            item.tag = i
            item.state = canvas.ink == colors[i] ? .on : .off
        }
        menu.addItem(.separator())
        for width in [2, 4, 6, 8, 12, 16, 24] {
            let item = menu.addItem(withTitle: "Толщина · \(width) px", action: #selector(style(_:)), keyEquivalent: "")
            item.target = self
            item.tag = width + 100
            item.state = canvas.weight == CGFloat(width) ? .on : .off
        }
        menu.popUp(positioning: nil, at: .zero, in: sender)
    }

    @objc private func style(_ item: NSMenuItem) {
        if item.tag >= 100 { canvas.weight = CGFloat(item.tag - 100) }
        else {
            canvas.ink = colors[item.tag]
            specials[0].swatch = canvas.ink
            specials[0].needsDisplay = true
        }
        window?.makeFirstResponder(canvas)
    }

    private func updateScale() {
        canvas.exportScale = exportScale
        specials[3].caption = "\(exportScale)% ⌄"
        specials[3].needsDisplay = true
    }

    @objc private func scaleMenu(_ sender: NSButton) {
        let menu = NSMenu()
        for value in scales {
            let item = menu.addItem(withTitle: "\(value)%", action: #selector(chooseScale(_:)), keyEquivalent: "")
            item.target = self
            item.tag = value
            item.state = exportScale == value ? .on : .off
            if let box = canvas.selectedRegion {
                if let size = CaptureFiles.outputSize(box.integral.size,percent:value) {
                    item.title += "  ·  \(Int(size.width)) × \(Int(size.height))"
                } else {
                    item.title += "  ·  слишком большой снимок"
                    item.isEnabled = false
                    menu.autoenablesItems = false
                }
            }
        }
        menu.popUp(positioning: nil, at: .zero, in: sender)
    }
    @objc private func chooseScale(_ item: NSMenuItem) {
        setScale(item.tag)
    }
}

extension CaptureBar {
    private func focus(_ index: Int?) {
        let all = buttons + specials
        keyboardIndex = index
        for (i, button) in all.enumerated() where button.focused != (i == index) {
            button.focused = i == index
        }
    }

    override func scrollWheel(with event: NSEvent) {
        let p = convert(event.locationInWindow,from:nil)
        guard event.modifierFlags.contains(.option), specials[3].frame.contains(p) else {
            super.scrollWheel(with:event)
            return
        }
        if event.phase == .began { wheelDelta = 0 }
        wheelDelta += event.scrollingDeltaY
        guard abs(wheelDelta) >= (event.hasPreciseScrollingDeltas ? 18 : 1) else { return }
        if wheelDelta > 0 { setScale(scales.first { $0 > exportScale } ?? 800) }
        else { setScale(scales.last { $0 < exportScale } ?? 100) }
        wheelDelta = 0
    }

    private func setScale(_ scale: Int) {
        exportScale = scale
        updateScale()
        canvas.restoreFocus()
    }

    private func handleKey(_ event: NSEvent) -> Bool {
        let code = event.keyCode
        if event.modifierFlags.intersection([.option,.shift,.command,.control]) == .option {
            let keys: [UInt16] = [18,19,20,21,23,22,26,28,83,84,85,86,87,88,89,91]
            if let index = keys.firstIndex(of: code) { setScale(100*(1+index%8)); return true }
        }
        let all = buttons + specials
        if code == 48 {
            let backwards = event.modifierFlags.contains(.shift)
            let current = keyboardIndex ?? (backwards ? 0 : -1)
            focus((current + (backwards ? all.count-1 : 1)) % all.count)
            return true
        }
        if let index = keyboardIndex {
            focus(nil)
            if code == 49 || code == 36 || code == 76 {
                all[index].performClick(nil)
                return true
            }
            if code == 53 { return true }
        }
        return false
    }

    override func rightMouseDown(with event: NSEvent) {
        let menu = NSMenu()
        menu.autoenablesItems = false
        func add(_ title: String, _ action: Selector, tag: Int = -1) -> NSMenuItem {
            let item = menu.addItem(withTitle: title, action: action, keyEquivalent: "")
            item.target = self
            item.tag = tag
            return item
        }
        let point = convert(event.locationInWindow, from: nil)
        if let button = buttons.first(where: { $0.frame.contains(point) }) {
            let index = button.tag
            add("«" + visibleTools[index].title + "»", #selector(toggleTool(_:))).isEnabled = false
            add("Переместить влево", #selector(moveToolLeft(_:)), tag: index).isEnabled = index > 0
            add("Переместить вправо", #selector(moveToolRight(_:)), tag: index).isEnabled = index+1 < buttons.count
            menu.addItem(.separator())
        }
        for (i,tool) in order.order.enumerated() {
            let item = add(tool.title, #selector(toggleTool(_:)), tag: i)
            item.state = order.hidden.contains(tool) ? .off : .on
            item.isEnabled = !tool.crops || item.state == .off || visibleTools.filter(\.crops).count > 1
        }
        menu.addItem(.separator())
        _ = add("Сбросить панель и положение", #selector(resetTools))
        menu.popUp(positioning: nil, at: point, in: self)
    }

    @objc private func toggleTool(_ sender: NSMenuItem) {
        guard order.order.indices.contains(sender.tag) else { return }
        let tool = order.order[sender.tag]
        if order.hidden.contains(tool) { order.hidden.remove(tool) }
        else if !tool.crops || visibleTools.filter(\.crops).count > 1 { order.hidden.insert(tool) }
        updateTools()
    }

    @objc private func moveToolLeft(_ sender: NSMenuItem) { swap(sender.tag,sender.tag-1) }
    @objc private func moveToolRight(_ sender: NSMenuItem) { swap(sender.tag,sender.tag+1) }
    private func swap(_ a: Int, _ b: Int) {
        guard visibleTools.indices.contains(a), visibleTools.indices.contains(b),
              let x = order.order.firstIndex(of: visibleTools[a]),
              let y = order.order.firstIndex(of: visibleTools[b]) else { return }
        order.order.swapAt(x,y)
        updateTools()
    }

    @objc private func resetTools() {
        order = ToolbarOrder("")
        userPosition = nil
        canvas.styleStore?.removeObject(forKey: "CaptureBarPosition")
        updateTools()
    }

    private func updateTools() {
        guard let bounds = superview?.bounds else { return }
        order.save(to: canvas.styleStore)
        rebuildTools()
        arrange(in: bounds, top: topInset)
        select(visibleTools.contains(canvas.tool) ? canvas.tool : visibleTools.first(where: \.crops) ?? .regionRectangle)
    }
}
