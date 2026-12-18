import AppKit

private final class BarButton: NSButton {
    var pixelGrid = false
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
        if active {
            // Keep the centre dark for white strokes and blue Classic artwork.
            NSColor(srgbRed: 0.075, green: 0.17, blue: 0.29, alpha: 1).setFill()
            background.fill()
            NSColor(srgbRed: 0.3, green: 0.72, blue: 1, alpha: 1).setStroke()
            background.lineWidth = 1.5
            background.stroke()
        } else if hover || isHighlighted || !caption.isEmpty {
            NSColor.white.withAlphaComponent(isHighlighted ? 0.24 : hover ? 0.15 : 0.065).setFill()
            background.fill()
        }
        if focused {
            NSColor.white.withAlphaComponent(active ? 0.15 : 0.22).setFill()
            background.fill()
        }
        if let swatch {
            let dot = NSBezierPath(ovalIn: CGRect(x: bounds.midX - 8, y: bounds.midY - 8, width: 16, height: 16))
            swatch.setFill()
            dot.fill()
            NSColor.white.withAlphaComponent(0.8).setStroke()
            dot.stroke()
        } else if let image {
            let size = ShareIcons.fittedSize(image,inside:min(pixelGrid ? 16 : 20, bounds.width-8))
            var rect = CGRect(x:bounds.midX-size.width/2,y:bounds.midY-size.height/2,width:size.width,height:size.height)
            if pixelGrid || size.width == size.height {
                var pixels = convertToBacking(rect)
                pixels.origin = CGPoint(x:pixels.minX.rounded(),y:pixels.minY.rounded())
                rect = convertFromBacking(pixels)
            }
            if let backdrop, !active && !isHighlighted {
                backdrop.setFill()
                NSBezierPath(roundedRect:rect.insetBy(dx:-3,dy:-3),xRadius:radius,yRadius:radius).fill()
            }
            image.draw(in:rect,from:.zero,operation:.sourceOver,fraction:1,respectFlipped:true,
                       hints:pixelGrid ? [.interpolation:NSImageInterpolation.none.rawValue] : nil)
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
    private var keyboardIndex: Int?
    private var topInset: CGFloat = 18
    private var manualPlacement = false
    private var buttons: [BarButton] = []
    private var specials: [BarButton] = []
    private var visibleButtons: [BarButton] { buttons + specials.filter { !$0.isHidden } }
    private var selecting = false
    private var dragOrigin: CGPoint?
    private var userPosition: CGPoint?
    var onAccept: (() -> Void)?
    var onCancel: (() -> Void)?
    private(set) var densityLabel = "1:1"
    private var factors: [CGFloat] = [1]
    private let iconStyle = IconPack.editorStyle
    private let preferences = Preferences()

    // Share the contrast decision with the cached artwork, including a zero
    // result. Weak keys let replaced packs and their images disappear.
    private static let backdrops = NSMapTable<NSImage,NSNumber>(
        keyOptions:[.weakMemory,.objectPointerPersonality],valueOptions:.strongMemory)
    static func contrastBackdrop(_ image: NSImage) -> NSColor? {
        guard !image.isTemplate else { return nil }
        func color(_ value:Int) -> NSColor? {
            value == 0 ? nil : (value < 0 ? NSColor.black : NSColor.white).withAlphaComponent(0.48)
        }
        if let cached = backdrops.object(forKey:image) { return color(cached.intValue) }
        guard let cg = image.cgImage(forProposedRect:nil,context:nil,hints:nil),
              let context = CGContext(data:nil,width:20,height:20,bitsPerComponent:8,bytesPerRow:80,
                    space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGBitmapInfo.byteOrder32Little.rawValue |
                        CGImageAlphaInfo.premultipliedFirst.rawValue),
              let pixels = context.data?.assumingMemoryBound(to:UInt8.self) else { return nil }
        context.draw(cg,in:CGRect(x:0,y:0,width:20,height:20))
        let plate = withExtendedLifetime(context) { syToolbarPlate(pixels,400,28) }
        backdrops.setObject(NSNumber(value:plate),forKey:image)
        return color(Int(plate))
    }

    private let colors: [NSColor] = [.systemRed, .systemOrange, .systemYellow, .systemGreen, .cyan,
                                      .systemBlue, .systemPurple, .systemPink, .white, .black]

    init(canvas: MarkCanvas) {
        self.canvas = canvas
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
            makeButton("Исходное разрешение", icon: "", fallback: "", action: #selector(showSize(_:))),
            makeButton("Готово · Enter", icon: "check", fallback: "✓", action: #selector(accept)),
            makeButton("Отмена · Esc", icon: "close", fallback: "×", action: #selector(cancel))
        ]
        specials[0].swatch = canvas.ink
        canvas.swatchChanged = { [weak self] color in
            self?.specials[0].swatch = color
            self?.specials[0].needsDisplay = true
        }
        showDensity("1:1")
        canvas.selectTool = { [weak self] in self?.select($0) }
        canvas.finish = { [weak self] in self?.accept() }
        canvas.cancel = { [weak self] in self?.cancel() }
        canvas.selectionPointerChanged = { [weak self] in self?.followSelection($0) }
        if !UserDefaults.standard.bool(forKey: "ShowQuickActions") {
            canvas.quickModeChanged = { [weak self] in self?.updateActions() }
            updateActions()
        }
    }

    required init?(coder: NSCoder) { nil }

    private func updateActions() {
        let hidden = canvas.quickSelection
        guard specials.last?.isHidden != hidden else { return }
        focus(nil)
        for button in specials.suffix(2) { button.isHidden = hidden }
        if let bounds = superview?.bounds { arrange(in: bounds, top: topInset) }
    }

    // Drive opacity directly from the drag, including the gap above the bar
    // on a display with a notch. Do not queue an animation per mouse event.
    private func followSelection(_ point: CGPoint?) {
        selecting = point != nil
        if isHidden {
            guard !selecting else { return }
            alphaValue = 0
            setPanelHidden(false)
        }
        if let point {
            let dx = max(0, frame.minX - point.x, point.x - frame.maxX)
            let dy = max(0, frame.minY - point.y, point.y - frame.maxY)
            let t = min(1, max(0, (hypot(dx, dy) - 44) / 96))
            alphaValue = t * t * (3 - 2 * t)
        } else if alphaValue < 1 {
            NSAnimationContext.runAnimationGroup { context in
                context.duration = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion ? 0 : 0.15
                animator().alphaValue = 1
            }
        }
    }

    override func hitTest(_ point: NSPoint) -> NSView? {
        selecting ? nil : super.hitTest(point)
    }

    private func setPanelHidden(_ hidden: Bool) {
        guard isHidden != hidden else { return }
        focus(nil)
        isHidden = hidden
        canvas.barFrame = hidden ? nil : frame
        if let window {
            canvas.updateCapturePointer(at: canvas.convert(window.mouseLocationOutsideOfEventStream, from: nil))
        }
        canvas.needsDisplay = true
    }

    private func makeButton(_ label: String, icon: String, fallback: String, action: Selector) -> BarButton {
        let button = BarButton(title: fallback, target: self, action: action)
        button.radius = preferences.corner(7,toolbar:true)
        button.isBordered = false
        button.focusRingType = .none
        button.refusesFirstResponder = true
        button.toolTip = uiString(label)
        button.setAccessibilityLabel(uiString(label))
        if !icon.isEmpty, let (image,pack) = ShareIcons.glyph(icon,style:iconStyle) {
            button.pixelGrid = pack.usesPixelGrid
            if pack == .apple {
                // A single palette colour can cover the number in a filled SF Symbol.
                let white = NSImage.SymbolConfiguration(paletteColors:[.white]).applying(.preferringMonochrome())
                button.image = image.withSymbolConfiguration(white) ?? image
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
        setPanelHidden(false)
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
        let all = visibleButtons
        let side = min(38, max(28, floor((limit - 44) / CGFloat(all.count))))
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
        canvas.barFrame = isHidden ? nil : frame
    }

    // Move only after a selection is committed. Keep the user's preferred
    // coordinates intact and respect a manual move for the rest of this capture.
    func avoidSelection(_ selection: CGRect?) {
        guard !manualPlacement, !isHidden, !selecting, let space = superview?.bounds else { return }
        let home = userPosition ?? CGPoint(x:floor(space.midX-frame.width/2),y:space.maxY-frame.height-topInset)
        guard let selection else { place(home); return }
        let blocked = selection.insetBy(dx:-10,dy:-10)
        let safe = CGRect(x:2,y:2,width:space.width-4,height:space.height-topInset-2)
        let origin = CGPoint(x:max(2,min(home.x,safe.maxX-frame.width)),
                             y:max(2,min(home.y,safe.maxY-frame.height)))
        let candidates = [origin, CGPoint(x:origin.x,y:blocked.minY-frame.height),
                          CGPoint(x:origin.x,y:blocked.maxY),CGPoint(x:blocked.minX-frame.width,y:origin.y),
                          CGPoint(x:blocked.maxX,y:origin.y)]
        let free = candidates.filter {
            let box = CGRect(origin:$0,size:frame.size)
            return safe.contains(box) && !box.intersects(selection)
        }
        func distance(_ p: CGPoint) -> CGFloat { hypot(p.x-origin.x,p.y-origin.y) }
        if let best = free.min(by:{ distance($0) < distance($1) }), best != frame.origin { place(best) }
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
        manualPlacement = true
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

    func showDensity(_ label: String) {
        densityLabel = label
        specials[3].caption = label
        specials[3].needsDisplay = true
    }

    func offer(_ choices: [CGFloat]) {
        factors = choices
        showDensity(caption(canvas.outputFactor) + " ⌄")
    }

    private func caption(_ value: CGFloat) -> String {
        value == value.rounded() ? "\(Int(value))×" : String(format:"%.2f×",Double(value))
    }

    private var availableFactors: [CGFloat] {
        RetinaScale.distinct(factors,for:canvas.logicalSelectionSize)
    }

    @objc private func chooseFactor(_ sender: NSMenuItem) {
        guard factors.indices.contains(sender.tag) else { return }
        let value = factors[sender.tag]
        guard availableFactors.contains(value) else { return }
        canvas.selectOutput(value)
        showDensity(caption(canvas.outputFactor) + " ⌄")
        canvas.restoreFocus()
    }

    @objc private func showSize(_ sender:NSButton) {
        let menu = NSMenu()
        let choices = availableFactors
        let selected = canvas.nativeSelectionSize
        for (i,factor) in factors.enumerated() where choices.contains(factor) {
            let size = RetinaScale.size(canvas.logicalSelectionSize,at:factor)
            let name = factor == 1 ? uiString("Исходное разрешение") : caption(factor)
            let item = menu.addItem(withTitle:name + " · \(Int(size.width)) × \(Int(size.height)) px",
                                    action:choices.count > 1 ? #selector(chooseFactor(_:)) : nil,keyEquivalent:"")
            item.target = self
            item.tag = i
            item.state = size == selected ? .on : .off
        }
        menu.popUp(positioning:nil,at:.zero,in:sender)
    }
}

extension CaptureBar {
    private func focus(_ index: Int?) {
        let all = visibleButtons
        keyboardIndex = index
        for (i, button) in all.enumerated() where button.focused != (i == index) {
            button.focused = i == index
        }
    }


    private func handleKey(_ event: NSEvent) -> Bool {
        let code = event.keyCode
        if code == 4, canvas.tool.crops,
           event.modifierFlags.intersection([.option,.command,.control]).isEmpty {
            if !event.isARepeat { setPanelHidden(!isHidden) }
            return true
        }
        let all = visibleButtons
        if code == 48 {
            setPanelHidden(false)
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
            let item = menu.addItem(withTitle: uiString(title), action: action, keyEquivalent: "")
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
