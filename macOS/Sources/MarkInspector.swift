import AppKit

private final class OptionButton: NSButton {
    var pick: (() -> Void)?
    var swatch: NSColor?
    var glyph = false
    var current = false
    private var over = false { didSet { needsDisplay = true } }
    private var hoverArea: NSTrackingArea?

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        guard glyph || swatch != nil, hoverArea == nil else { return }
        let area = NSTrackingArea(rect: .zero, options: [.activeInKeyWindow,.inVisibleRect,.mouseEnteredAndExited],
                                  owner: self)
        addTrackingArea(area)
        hoverArea = area
    }

    override func mouseEntered(with event: NSEvent) { over = true }
    override func mouseExited(with event: NSEvent) { over = false }

    override func draw(_ dirtyRect: NSRect) {
        if let swatch {
            let radius: CGFloat = over ? 13 : 11.5
            let center = CGRect(x: bounds.midX,y: bounds.midY,width: 0,height: 0)
            let dot = NSBezierPath(ovalIn: center.insetBy(dx: -radius,dy: -radius))
            swatch.setFill()
            dot.fill()
            NSColor.white.withAlphaComponent(0.28).setStroke()
            dot.lineWidth = 0.75
            dot.stroke()
            if current || isHighlighted {
                let ring = NSBezierPath(ovalIn: center.insetBy(dx: -14,dy: -14))
                NSColor.white.setStroke()
                ring.lineWidth = 1.5
                ring.stroke()
            }
            return
        }
        if glyph {
            if over || isHighlighted {
                NSColor.white.withAlphaComponent(isHighlighted ? 0.22 : 0.10).setFill()
                NSBezierPath(roundedRect: bounds.insetBy(dx: 1,dy: 1),xRadius: 9,yRadius: 9).fill()
            }
            let symbol = NSAttributedString(string: title,attributes:[.font: font ?? NSFont.systemFont(ofSize: 26)])
            let size = symbol.size()
            symbol.draw(at: CGPoint(x: (bounds.midX-size.width/2).rounded(),y: (bounds.midY-size.height/2).rounded()))
            return
        }
        super.draw(dirtyRect)
    }

    @objc func choose() { pick?() }
}

// A canvas subview, separate from the bitmap and from text input's responder chain.
final class MarkInspector: NSView, NSTextFieldDelegate {
    private enum Panel { case cursor, font, size, ink, fill, outline, line, symbol, radius, dash, strength, opacity }
    private var panel: Panel?
    private(set) var samplePending = false
    private weak var field: NSTextField?
    private weak var preview: NSView?
    private weak var colorPicker: MarkColorPicker?
    private weak var opacityLabel: NSTextField?
    private weak var opacitySlider: NSSlider?
    private weak var colorButton: OptionButton?
    private var trackingColor = false
    private var pendingChange = false
    var showingColor: Bool { colorKey != nil }

    private func trackColor(_ tracking: Bool) {
        if pendingChange { style.save(for: tool, to: canvas?.styleStore) }
        pendingChange = false
        trackingColor = tracking
    }
    private var colorKey: WritableKeyPath<MarkStyle, NSColor>? {
        switch panel {
        case .ink: return \.ink
        case .fill: return \.fill
        case .outline: return \.outline
        default: return nil
        }
    }
    private let preferences = Preferences()
    private weak var canvas: MarkCanvas?
    private var tool: Tool = .select
    private var style = MarkStyle()
    private static let swatches = (0..<sySwatchCount()).map { index -> NSColor in
        let value = sySwatch(index)
        return NSColor(srgbRed: CGFloat(value >> 16) / 255, green: CGFloat((value >> 8) & 255) / 255,
                       blue: CGFloat(value & 255) / 255, alpha: 1)
    } + [.black, .systemRed, .systemOrange, .systemGreen, .systemBlue, .systemPurple]
    override var isFlipped: Bool { true }

    init(canvas: MarkCanvas) {
        self.canvas = canvas
        super.init(frame: .zero)
        wantsLayer = true
        layer?.cornerRadius = preferences.corner(10,toolbar:true)
        layer?.backgroundColor = NSColor(white: 0.12, alpha: 0.99).cgColor
        layer?.borderColor = NSColor.white.withAlphaComponent(0.2).cgColor
        layer?.borderWidth = 1
        appearance = NSAppearance(named: .darkAqua)
    }
    required init?(coder: NSCoder) { nil }

    func show(_ tool: Tool, _ style: MarkStyle, expand: Bool = false) {
        if self.tool == tool && self.style == style && panel == nil && !expand && !isHidden && tool.styled { return }
        trackColor(false)
        samplePending = false
        self.tool = tool
        self.style = style
        panel = expand && tool == .emoji ? .symbol : nil
        isHidden = !tool.styled
        if isHidden { subviews.forEach { $0.removeFromSuperview() } }
        else { render() }
    }

    func palette() {
        if tool == .cursor && style.cursor != .custom { toggle(.cursor) }
        else if tool == .emoji { toggle(.symbol) }
        else if tool.has(SY_INK) { toggle(.ink) }
        else { toggle(tool.has(SY_OPACITY) ? .opacity : .strength) }
    }

    private func toggle(_ page: Panel) {
        samplePending = false
        panel = panel == page ? nil : page
        render()
    }

    private func apply(_ change: (inout MarkStyle) -> Void) {
        change(&style)
        canvas?.applyStyle(style)
        panel = nil
        samplePending = false
        render()
        canvas?.restoreFocus()
    }

    private func button(_ title: String, _ hint: String, _ rect: CGRect, color: NSColor? = nil,
                        active: Bool = false, fontSize: CGFloat = 13, action: @escaping (MarkInspector) -> Void) {
        let caption = color != nil && !title.isEmpty ? " " + title : title
        let button = OptionButton(title: caption, target: nil, action: #selector(OptionButton.choose))
        button.target = button
        button.pick = { [weak self] in if let self { action(self) } }
        button.frame = rect
        button.toolTip = hint
        button.setAccessibilityLabel(hint)
        button.refusesFirstResponder = true
        button.isBordered = false
        button.font = .systemFont(ofSize: fontSize, weight: .medium)
        if fontSize >= 19 { button.font = NSFont(name: "AppleColorEmoji", size: fontSize) }
        button.contentTintColor = .white
        button.glyph = fontSize >= 19
        button.current = active
        if title.isEmpty { button.swatch = color }
        if button.glyph || button.swatch != nil {
            button.setAccessibilityValue(active ? 1 : 0)
            addSubview(button)
            return
        }
        button.wantsLayer = true
        button.layer?.cornerRadius = preferences.corner(6,toolbar:true)
        button.layer?.backgroundColor = (active ? NSColor.systemBlue : NSColor.white.withAlphaComponent(0.085)).cgColor
        if let color {
            button.image = chip(color)
            button.imagePosition = .imageLeading
        }
        addSubview(button)
    }

    private func chip(_ color: NSColor) -> NSImage {
        let side: CGFloat = 14
        return NSImage(size: CGSize(width: side, height: side), flipped: false) { rect in
            let path = NSBezierPath(ovalIn: rect.insetBy(dx: 1, dy: 1))
            color.setFill()
            path.fill()
            NSColor.white.withAlphaComponent(0.65).setStroke()
            path.stroke()
            if color.alphaComponent == 0 {
                NSColor.systemRed.setStroke()
                NSBezierPath.strokeLine(from: CGPoint(x: 2, y: 2), to: CGPoint(x: side-2, y: side-2))
            }
            return true
        }
    }

    private func render() {
        trackColor(false)
        subviews.forEach { $0.removeFromSuperview() }
        var x: CGFloat = 6
        func item(_ name: String, _ width: CGFloat, _ page: Panel, _ color: NSColor? = nil, hint: String? = nil) {
            button(name, hint ?? name, CGRect(x: x, y: 6, width: width, height: 28), color: color,
                   active: panel == page, fontSize: page == .symbol ? 19 : 13) { $0.toggle(page) }
            if panel == page && color != nil { colorButton = subviews.last as? OptionButton }
            x += width + 4
        }
        if tool.has(SY_FONT) {
            item(style.face, 96, .font, hint: "Шрифт")
            button("Ж", "Полужирный", CGRect(x: x, y: 6, width: 30, height: 28), active: style.bold) {
                $0.apply { $0.bold.toggle() }
            }
            x += 34
        }
        if tool == .emoji { item(style.symbol, 42, .symbol, hint: "Выбрать эмодзи") }
        if tool == .cursor { item(style.cursor.title + " ▾",142,.cursor,hint:"Вид указателя") }
        let nativeCursor = tool == .cursor && style.cursor != .custom
        if tool.has(SY_FONT) || tool == .emoji || tool == .cursor { item("\(Int(style.size)) px ▾", 68, .size, hint: "Размер") }
        if !nativeCursor && tool.has(SY_INK) { item(tool.has(SY_FONT) ? "Текст" : "Цвет", 72, .ink, style.ink) }
        if !nativeCursor && tool.has(SY_FILL) { item("Заливка", 88, .fill, style.fill) }
        if tool.has(SY_OUTLINE) { item("Обводка", 92, .outline, style.outline) }
        if !nativeCursor && tool.has(SY_WIDTH) { item("\(Int(style.thickness)) px ▾", 62, .line, hint: "Толщина обводки") }
        if tool.has(SY_RADIUS) { item("R \(Int(style.radius))", 54, .radius, hint: "Скругление углов") }
        if tool.has(SY_DASH) { item(["━━","╍╍","•••"][style.dash], 46, .dash, hint: "Стиль линии") }
        if tool.has(SY_OPACITY) { item("Непрозр. \(Int((style.opacity*100).rounded()))%", 130, .opacity, hint: "Непрозрачность") }
        if tool.has(SY_STRENGTH) {
            let label = tool == .magnify ? String(format: "Лупа ×%.1f",1+style.strength/10) : "Сила \(Int(style.strength))"
            let hint = tool == .spotlight ? "Общая сила затемнения для всех областей подсветки" : "Сила эффекта"
            item(label + " ▾", 112, .strength, hint: hint)
        }
        var width = x + 2, height: CGFloat = 40
        if let panel {
            let choices: [String]
            var columns = 6, cell: CGFloat = 44, row: CGFloat = 34
            switch panel {
            case .cursor:
                choices = CursorStamp.allCases.map(\.title)
                columns = 3
                cell = 153
                row = 43
            case .symbol:
                choices = (0..<sySymbolCount()).map { sharedName(sySymbol($0)) }
                columns = 7
                cell = 43
                row = 41
            case .font:
                choices = ["Системный", "Helvetica", "Arial", "Georgia", "Menlo", "Verdana", "Courier", "Times"]
                columns = 4
                cell = 110
            case .size: choices = [10,12,14,16,18,20,24,28,32,36,40,48,56,64,72,80,96,120,144,160,192,256,320,384].map(String.init)
            case .dash:
                choices = ["Сплошная", "Штрихи", "Точки"]
                columns = 3
                cell = 95
            case .opacity: choices = [0,10,20,30,40,50,60,70,80,90,95,100].map(String.init)
            case .strength: choices = [1,3,5,8,10,12,15,20,25,30,40,50].map(String.init)
            case .radius: choices = [0,2,4,6,8,10,12,16,20,32,64,100].map(String.init)
            case .line: choices = [1,2,3,4,5,6,8,10,12,16,20,24].map(String.init)
            default:
                choices = Self.swatches.indices.map { String(format: "#%06X", sySwatch(UInt32($0))) }
                columns = 8
                cell = 32
            }
            let spectrum = colorKey != nil && (canvas?.bounds.width ?? 0) >= 550
            let gridWidth = CGFloat(columns)*cell + (spectrum ? 270 : 0)
            let header = width
            width = max(width, gridWidth + 12)
            if width > header {
                for button in subviews { button.frame.origin.x += floor((width-header)/2) }
            }
            let start = (width - gridWidth)/2
            for (i, value) in choices.enumerated() {
                let rect = CGRect(x: start + CGFloat(i%columns)*cell, y: 40 + CGFloat(i/columns)*row,
                                  width: cell-2, height: row-2)
                height = rect.maxY + 6
                switch panel {
                case .cursor:
                    let stamp = CursorStamp.allCases[i]
                    button(value, value, rect, active: style.cursor == stamp) { view in
                        view.apply { $0.cursor = stamp }
                    }
                    if let button = subviews.last as? NSButton {
                        let cursor = stamp.system ?? .arrow
                        let icon = cursor.image.copy() as? NSImage
                        icon?.size = CGSize(width: 27 * cursor.image.size.width / cursor.image.size.height,height: 27)
                        button.image = icon
                        button.imagePosition = .imageLeading
                        button.alignment = .center
                    }
                case .symbol:
                    button(value, value, rect, active: style.symbol == value, fontSize: 28) { view in
                        view.apply { $0.symbol = value }
                    }
                case .font:
                    button(value, value, rect, active: value == style.face) { view in view.apply { $0.face = value } }
                case .dash:
                    button(value, value, rect, active: i == style.dash) { view in view.apply { $0.dash = i } }
                case .size, .line, .radius, .opacity, .strength:
                    guard let number = Int(value) else { continue }
                    let suffix = panel == .opacity ? "%" : panel == .strength ? "" : " px"
                    button(value, value + suffix, rect, active: number == currentValue) { view in view.setNumber(number) }
                case .ink, .fill, .outline:
                    let key = panel == .ink ? \MarkStyle.ink : panel == .fill ? \MarkStyle.fill : \MarkStyle.outline
                    let color = Self.swatches[i]
                    let name = i < Int(sySwatchCount()) ? value : ["Чёрный","Красный","Оранжевый","Зелёный","Синий","Фиолетовый"][i-Int(sySwatchCount())]
                    button("", name, rect, color: color, active: style[keyPath: key].markHex == color.markHex) { view in
                        view.setColor(color)
                    }
                }
            }
            if let key = colorKey {
                let color = style[keyPath: key]
                if spectrum {
                    let picker = MarkColorPicker(color: color, frame: CGRect(x:start+268,y:40,width:254,height:232))
                    let preview = NSView(frame:CGRect(x:start+268,y:height+32,width:254,height:26))
                    preview.wantsLayer = true
                    preview.layer?.cornerRadius = 5
                    preview.layer?.borderWidth = 1
                    preview.layer?.borderColor = NSColor.white.withAlphaComponent(0.6).cgColor
                    preview.layer?.backgroundColor = color.cgColor
                    addSubview(preview)
                    self.preview = preview
                    self.colorPicker = picker
                    picker.changed = { [weak self] in self?.liveColor($0, source: .picker) }
                    picker.tracking = { [weak self] in self?.trackColor($0) }
                    addSubview(picker)
                }
                addField(color.markHex, x: start, y: height, width: 126)
                button("Пипетка", "Взять цвет со снимка", CGRect(x: start+132,y: height,width: 122,height: 26),
                       active: samplePending) { view in
                    view.samplePending.toggle()
                    view.canvas?.restoreFocus()
                    view.render()
                }
                height += 32
                let alpha = Int((color.alphaComponent*100).rounded())
                let label = NSTextField(labelWithString: "Альфа \(alpha)%")
                label.frame = CGRect(x:start,y:height+4,width:90,height:19)
                label.font = .monospacedDigitSystemFont(ofSize:12, weight:.medium)
                addSubview(label)
                opacityLabel = label
                slider(at: start+88, y: height, value: alpha, range: 0...100,
                       width: 166, name: "Непрозрачность цвета")
                height += 32
                if panel != .ink {
                    button("Без цвета", "Без цвета", CGRect(x: start,y: height,width: 254,height: 26), color: .clear) {
                        $0.setColor(.clear)
                    }
                    height += 32
                }
            } else if panel == .font {
                button("Все установленные шрифты…", "Все шрифты", CGRect(x: start,y: height,width: 438,height: 27)) {
                    $0.fontMenu()
                }
                height += 32
            } else if let range = numberRange {
                let value = currentValue
                slider(at: start, y: height, value: value, range: range, width: 158, name: "Точное значение")
                addField(String(value), x: start+162, y: height, width: 57)
                button("✓", "Применить", CGRect(x: start+223,y: height,width: 39,height: 26)) { $0.commitValue() }
                height += 32
            }
        }
        frame.size = CGSize(width: width, height: height)
        canvas?.positionInspector()
    }
}

extension MarkInspector {
    private var numberRange: ClosedRange<Int>? {
        switch panel {
        case .size: 8...384
        case .line: ([Tool.arrow,.line,.freehand].contains(tool) ? 1 : 0)...40
        case .radius: 0...200
        case .strength: 1...50
        case .opacity: 0...100
        default: nil
        }
    }

    private var currentValue: Int {
        switch panel {
        case .size: Int(style.size)
        case .line: Int(style.thickness)
        case .radius: Int(style.radius)
        case .strength: Int(style.strength)
        case .opacity: Int((style.opacity*100).rounded())
        default: 0
        }
    }

    private func setNumber(_ number: Int) {
        guard let range = numberRange else { return }
        let value = CGFloat(min(range.upperBound,max(range.lowerBound,number)))
        let property = panel
        let font = tool.has(SY_FONT)
        apply {
            switch property {
            case .size: $0.size = value
            case .line:
                $0.thickness = value
                if font && value > 0 && $0.outline.alphaComponent == 0 { $0.outline = .black }
            case .radius: $0.radius = value
            case .strength: $0.strength = value
            case .opacity: $0.opacity = value / 100
            default: break
            }
        }
    }

    private enum ColorSource { case picker, hex, alpha }

    private func liveColor(_ color: NSColor, source: ColorSource) {
        guard let key = colorKey else { return }
        if style[keyPath:key] != color {
            style[keyPath:key] = color
            if panel == .outline && style.thickness == 0 && color.alphaComponent > 0 { style.thickness = 2 }
            canvas?.applyStyle(style, continuing: pendingChange, persist: !trackingColor)
            pendingChange = trackingColor
        }
        // Keep the same control under the pointer throughout a drag.
        if source != .hex { field?.stringValue = color.markHex }
        if source != .picker { colorPicker?.synchronize(color) }
        colorPicker?.alpha = color.alphaComponent
        preview?.layer?.backgroundColor = color.cgColor
        let alpha = Int((color.alphaComponent*100).rounded())
        opacityLabel?.stringValue = "Альфа \(alpha)%"
        if source != .alpha { opacitySlider?.integerValue = alpha }
        colorButton?.image = chip(color)
        for case let button as OptionButton in subviews where button.swatch != nil {
            let active = button.swatch == color
            if button.current != active {
                button.current = active
                button.setAccessibilityValue(active ? 1 : 0)
                button.needsDisplay = true
            }
        }
    }

    func controlTextDidBeginEditing(_ notification: Notification) {
        if colorKey != nil { trackColor(true) }
    }
    func controlTextDidChange(_ notification: Notification) {
        guard colorKey != nil, let text = field?.stringValue, let color = NSColor.markColor(text) else { return }
        liveColor(color,source:.hex)
    }
    func controlTextDidEndEditing(_ notification: Notification) {
        if colorKey != nil { trackColor(false) }
    }

    private func setColor(_ color: NSColor) {
        guard let key = colorKey else { return }
        let isOutline = panel == .outline
        apply {
            $0[keyPath: key] = color
            if isOutline && $0.thickness == 0 && color.alphaComponent > 0 { $0.thickness = 2 }
        }
    }

    func acceptSample(_ color: NSColor) {
        if samplePending { setColor(color) }
    }

    func dismiss() -> Bool {
        guard panel != nil else { return false }
        if samplePending { samplePending = false }
        else { panel = nil }
        canvas?.restoreFocus()
        render()
        return true
    }

    private func slider(at x: CGFloat, y: CGFloat, value: Int, range: ClosedRange<Int>, width: CGFloat, name: String) {
        let slider = InspectorSlider(value: Double(value), minValue: Double(range.lowerBound), maxValue: Double(range.upperBound),
                              target: self, action: #selector(adjust(_:)))
        slider.frame = CGRect(x:x,y:y,width:width,height:26)
        slider.isContinuous = colorKey != nil
        if colorKey != nil {
            opacitySlider = slider
            slider.tracking = { [weak self] in self?.trackColor($0) }
        }
        slider.toolTip = name
        slider.setAccessibilityLabel(name)
        addSubview(slider)
    }

    @objc private func adjust(_ slider: NSSlider) {
        if let key = colorKey {
            let color = NSColor.markColor(field?.stringValue ?? "") ?? style[keyPath: key]
            liveColor(color.withAlphaComponent(slider.doubleValue.rounded()/100), source: .alpha)
        }
        else { setNumber(Int(slider.doubleValue.rounded())) }
    }

    private func addField(_ text: String, x: CGFloat, y: CGFloat, width: CGFloat) {
        let input = NSTextField(string: text)
        input.frame = CGRect(x:x,y:y+1,width:width,height:24)
        input.alignment = .center
        input.font = .monospacedDigitSystemFont(ofSize: 13, weight: .regular)
        input.delegate = self
        input.target = self
        input.action = #selector(commitValue)
        input.toolTip = colorKey == nil ? "Введите значение и нажмите Enter" : "#RGB, #RRGGBB или #RRGGBBAA"
        input.setAccessibilityLabel(colorKey == nil ? "Значение" : "HEX")
        addSubview(input)
        field = input
    }

    @objc private func commitValue() {
        guard let text = field?.stringValue else { return }
        if colorKey != nil, let color = NSColor.markColor(text) {
            liveColor(color,source:.hex)
            _ = dismiss()
        }
        else if numberRange != nil, let value = Int(text) { setNumber(value) }
        else { NSSound.beep(); field?.selectText(nil) }
    }

    func control(_ control: NSControl, textView: NSTextView, doCommandBy commandSelector: Selector) -> Bool {
        if commandSelector == #selector(NSResponder.cancelOperation(_:)) { return dismiss() }
        if commandSelector == #selector(NSResponder.insertNewline(_:)) { commitValue(); return true }
        return false
    }

    private func fontMenu() {
        let menu = NSMenu()
        for family in NSFontManager.shared.availableFontFamilies where !family.hasPrefix(".") {
            let item = menu.addItem(withTitle: family, action: #selector(selectFont(_:)), keyEquivalent: "")
            item.target = self
            item.state = family == style.face ? .on : .off
        }
        menu.popUp(positioning: nil, at: CGPoint(x: 4,y: bounds.maxY), in: self)
    }
    @objc private func selectFont(_ item: NSMenuItem) { apply { $0.face = item.title } }
}
