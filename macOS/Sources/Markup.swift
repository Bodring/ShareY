import AppKit
import CoreImage

enum Tool: String, CaseIterable {
    case regionRectangle = "RegionRectangle", regionEllipse = "RegionEllipse", regionFreehand = "RegionFreehand"
    case select = "Select", rectangle = "Rectangle", ellipse = "Ellipse", line = "Line", arrow = "Arrow"
    case freehand = "Freehand", text = "Text", speech = "SpeechBalloon", step = "Step", image = "Image"
    case clone = "Clone", emoji = "Emoji", cursor = "Cursor", highlight = "Highlight", eraser = "SmartEraser"
    case blur = "Blur", pixelate = "Pixelate", magnify = "Magnify", spotlight = "Spotlight"

    static let ordered = (1...LB_TOOLS).compactMap { Tool(rawValue: sharedName(syToolName(Int32($0)))) }

    private static let titles: [Tool:String] = {
        let locale = Bundle.main.preferredLocalizations.first ?? "ru"
        let languages = ["ru","en","de","es","fr","zh"]
        let language = UInt32(languages.firstIndex { locale == $0 || locale.hasPrefix($0 + "-") } ?? 0)
        return Dictionary(uniqueKeysWithValues:(1...LB_TOOLS).compactMap { id -> (Tool,String)? in
            guard let tool = Tool(rawValue:sharedName(syToolName(Int32(id)))) else { return nil }
            return (tool,sharedName(syToolTitle(Int32(id),language)))
        })
    }()

    var title: String { Self.titles[self] ?? rawValue }

    var crops: Bool { self == .regionRectangle || self == .regionEllipse || self == .regionFreehand }
}

struct Mark {
    let tool: Tool
    var points: [CGPoint]
    var color: NSColor
    var width: CGFloat
    var text = ""
    var style = MarkStyle()
    var picture: NSImage?
    var source: CGPoint?
    var rotation: CGFloat = 0
    var locked = false

    var rect: CGRect {
        guard let first = points.first else { return .null }
        var left = first.x, right = first.x, bottom = first.y, top = first.y
        for point in points.dropFirst() {
            left = min(left, point.x)
            right = max(right, point.x)
            bottom = min(bottom, point.y)
            top = max(top, point.y)
        }
        return CGRect(x:left,y:bottom,width:right-left,height:top-bottom)
    }

    func path() -> NSBezierPath {
        switch tool {
        case .regionEllipse, .ellipse: return NSBezierPath(ovalIn: rect)
        case .regionFreehand, .freehand, .line, .arrow:
            let path = NSBezierPath()
            path.move(to: points[0])
            for point in points.dropFirst() { path.line(to: point) }
            if tool == .regionFreehand { path.close() }
            return path
        default: return NSBezierPath(rect: rect)
        }
    }

    mutating func move(by delta: CGPoint) {
        points = points.map { CGPoint(x: $0.x + delta.x, y: $0.y + delta.y) }
    }
}

@MainActor
final class MarkCanvas: NSView {
    private static let filters = CIContext(options: [.cacheIntermediates: false])
    let original: CGImage
    private var retinaImage: CGImage?
    private var nativeImage: CGImage { outputFactor > 1 ? (retinaImage ?? original) : original }
    private var density: CGFloat { outputFactor > 1 ? 2 : 1 }
    private(set) var outputFactor: CGFloat = 1
    private lazy var filterSource = CIImage(cgImage:nativeImage)
    private lazy var effects: NSCache<NSString,CGImage> = {
        let cache = NSCache<NSString,CGImage>()
        cache.countLimit = 12
        cache.totalCostLimit = 16 * 1024 * 1024
        return cache
    }()
    private var base: NSImage
    private let area: CGRect
    private(set) var marks: [Mark] = [] {
        didSet {
            if quick { quickModeChanged?() }
            if isCapture && drag == nil && draft == nil { updateBarPosition() }
        }
    }
    private typealias Snapshot = (marks: [Mark], selected: IndexSet, frame: Mark?)
    private var history: [Snapshot] = []
    private var redoHistory: [Snapshot] = []
    private(set) var selectedIndices = IndexSet() {
        didSet {
            if selectedIndices != oldValue { groupFrame = nil }
        }
    }
    private(set) var selection: Int? {
        get { selectedIndices.count == 1 ? selectedIndices.first : nil }
        set { selectedIndices = newValue.map { IndexSet(integer:$0) } ?? IndexSet() }
    }
    private var groupDrag: MarkGroup?
    private(set) var groupFrame: Mark?
    private var marquee: (origin: CGPoint, initial: IndexSet, rect: CGRect)?
    private var transformFrame: Mark? {
        if let selection { return marks[selection] }
        guard selectedIndices.count > 1 else { return nil }
        return groupFrame ?? MarkGroup.bounds(in:marks,selected:selectedIndices)
    }
    private var draft: Mark?
    private var drag: (index: Int, grip: Int, mark: Mark, origin: CGPoint)?
    private var tracking: NSTrackingArea?
    private var hover: CGRect?
    // Keep the cursor in view coordinates. Zoom and pan change the sampled
    // image pixel even when macOS sends no new mouse movement.
    private var pointer: CGPoint?
    var loupe = CaptureLoupe()
    private var wheelDelta: CGFloat = 0
    var dimming: CGFloat = 0.52
    var cropChanged: ((CGRect?) -> Void)?
    func updateBarPosition() {
        guard let box = selectedRegion else { cropChanged?(nil); return }
        cropChanged?(CGRect(x:offset.x + box.minX * scale, y:offset.y + box.minY * scale,
                            width:box.width * scale, height:box.height * scale))
    }
    var toolbarKey: ((NSEvent) -> Bool)?
    var clearBarFocus: (() -> Void)?
    var exportScale = 100 { didSet { needsDisplay = true } }
    var logicalSelectionSize: CGSize {
        let rect = (crop?.rect ?? area).integral.intersection(area)
        return rect.size
    }
    var nativeSelectionSize: CGSize { RetinaScale.size(logicalSelectionSize,at:outputFactor) }

    // Preserve the logical space of an in-progress drag, including its history.
    func adoptRetina(_ image: CGImage, factor: CGFloat = 2) -> Bool {
        guard image.width == 2 * original.width, image.height == 2 * original.height,
              factor > 1, factor <= 2,
              CaptureFiles.outputSize(CGSize(width:image.width,height:image.height),percent:100) != nil else { return false }
        retinaImage = image
        selectOutput(factor)
        return true
    }

    func selectOutput(_ factor: CGFloat) {
        guard retinaImage != nil, (1...2).contains(factor) else { return }
        let old = density
        outputFactor = factor
        needsDisplay = true
        guard old != density else { return }
        base = NSImage(cgImage:nativeImage,size:area.size)
        base.cacheMode = .never
        filterSource = CIImage(cgImage:nativeImage)
        effects.removeAllObjects()
    }
    var canExport: Bool {
        guard crop != nil else { return false }
        return CaptureFiles.outputSize(nativeSelectionSize,percent:exportScale) != nil
    }
    var previousRegion: CGRect?
    var selectedRegion: CGRect? { crop?.rect }
    #if LAUNCH_CHECKS
    var styleStore: UserDefaults?
    #else
    var styleStore: UserDefaults? = .standard
    #endif
    private var moving = false
    private var duplicateOnDrag = false
    private var styleSample: MarkStyle?
    private var guides = (x: SYSnap(), y: SYSnap())
    private var snapRects: [CGRect] = []
    private(set) var zoom: CGFloat = 1
    private var pan = CGPoint.zero
    private var sample: CGPoint?
    private var scale: CGFloat { max(0.001,zoom * min(bounds.width / area.width, bounds.height / area.height)) }
    private var offset: CGPoint {
        CGPoint(x: (bounds.width - area.width * scale) / 2 + pan.x, y: (bounds.height - area.height * scale) / 2 + pan.y)
    }
    var isCapture = false
    var quick = false { didSet { quickModeChanged?() } }
    var quickSelection: Bool { quick && tool.crops && marks.isEmpty }
    var quickModeChanged: (() -> Void)?
    var selectionPointerChanged: ((CGPoint?) -> Void)?
    private var selectingRegion: Bool { draft?.tool.crops == true || drag?.mark.tool.crops == true }
    var magnifier = true { didSet { needsDisplay = true } }
    var frameRatio = 0
    var targets: [CGRect] = []
    private var space = false
    private var crop: Mark? { marks.last { $0.tool.crops } }
    var hasCrop: Bool { crop != nil }
    var cancel: (() -> Void)?
    private var editing: Mark?
    private var editingIndex: Int?
    private var input: CaptionInput?
    private var styles: [Tool: MarkStyle] = [:]
    private lazy var inspector = MarkInspector(canvas: self)
    weak var anchorButton: NSButton?
    var barFrame: CGRect? { didSet { positionInspector() } }
    var swatchChanged: ((NSColor) -> Void)?
    var tool = Tool.arrow {
        willSet { endInput() }
        didSet {
            hover = nil
            pointer = nil
            quickModeChanged?()
            sample = nil
            selection = nil
            refreshStyle(expand: true)
            needsDisplay = true
        }
    }
    var ink = NSColor.systemRed
    var weight: CGFloat = 4
    var selectTool: ((Tool) -> Void)?
    var finish: (() -> Void)?
    var copyRegionText: (() -> Void)?

    init(_ image: CGImage) {
        original = image
        area = CGRect(x: 0, y: 0, width: image.width, height: image.height)
        base = NSImage(cgImage: image, size: area.size)
        base.cacheMode = .never
        super.init(frame: area)
    }

    required init?(coder: NSCoder) { nil }
    override var acceptsFirstResponder: Bool { true }
    override func resetCursorRects() { addCursorRect(bounds, cursor: tool == .select ? .arrow : .crosshair) }

    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
    override func rightMouseDown(with event: NSEvent) {
        guard drag == nil, draft == nil, marquee == nil, !dismissProperties() else { return }
        endInput()
        let p = point(event)
        let onHandle = transformFrame?.handle(at:p,tolerance:6/scale) != nil
        guard let index = onHandle ? selectedIndices.first : object(at:p) else {
            if marks.contains(where:{ $0.locked && $0.hit(p,margin:5/scale) }) {
                let menu = NSMenu()
                let item = menu.addItem(withTitle:"Разблокировать всё",action:#selector(editCommand(_:)),keyEquivalent:"")
                item.tag = 13
                item.target = self
                NSMenu.popUpContextMenu(menu,with:event,for:self)
            } else { cancel?() }
            return
        }
        guard marks[index].tool.isLayer else { return }
        clearBarFocus?()
        if !selectedIndices.contains(index) { selection = index }
        refreshStyle()
        needsDisplay = true
        restoreFocus()
        let menu = layerMenu(for:index)
        addEditingCommands(menu)
        NSMenu.popUpContextMenu(menu, with:event, for:self)
    }

    func layerMenu(for index: Int) -> NSMenu {
        let menu = NSMenu(title:uiString("Порядок слоёв"))
        menu.autoenablesItems = false
        for order in LayerOrder.allCases {
            let item = menu.addItem(withTitle:order.title, action:#selector(orderFromMenu(_:)),
                                    keyEquivalent:order.towardFront ? "]" : "[")
            item.keyEquivalentModifierMask = order.modifiers
            item.target = self
            item.tag = order.rawValue
            let chosen = selectedIndices.contains(index) ? selectedIndices : IndexSet(integer:index)
            item.isEnabled = order.permutation(in:marks,selection:chosen) != nil
        }
        return menu
    }

    @objc private func orderFromMenu(_ item: NSMenuItem) {
        if let order = LayerOrder(rawValue:item.tag) { reorder(order) }
    }

    private func reorder(_ order: LayerOrder) {
        guard editing == nil, draft == nil, drag == nil, marquee == nil,
              let order = order.permutation(in:marks,selection:selectedIndices) else { return }
        checkpoint()
        let frame = groupFrame
        marks = order.map { marks[$0] }
        selectedIndices = IndexSet(order.indices.filter { selectedIndices.contains(order[$0]) })
        groupFrame = frame
    }

    private func handleSelectionKey(_ event: NSEvent) -> Bool {
        guard input == nil, !(window?.firstResponder is NSTextView), drag == nil, draft == nil, marquee == nil else { return false }
        if event.modifierFlags.contains(.command) {
            switch event.keyCode {
            case 17 where hasCrop && copyRegionText != nil && event.modifierFlags.intersection([.shift,.control,.option]).isEmpty:
                if !event.isARepeat { copyRegionText?() }
                return true
            case 24,69: changeZoom(zoom*1.25); return true
            case 27,78: changeZoom(zoom/1.25); return true
            case 29,82: changeZoom(1); return true
            case 1: saveProject(); return true
            case 37: toggleLock(all:event.modifierFlags.contains(.shift)); return true
            case 8 where event.modifierFlags.contains(.option): copyStyle(); return true
            case 9 where event.modifierFlags.contains(.option): pasteStyle(); return true
            default: break
            }
        }
        if event.keyCode == 0, event.modifierFlags.intersection([.command,.control,.option,.shift]) == .command {
            if tool != .select {
                selectTool?(.select)
                if tool != .select { tool = .select }
            }
            clearBarFocus?()
            selectedIndices = IndexSet(marks.indices.filter { marks[$0].tool.isLayer && !marks[$0].locked })
            refreshStyle()
            needsDisplay = true
            return true
        }
        guard let order = LayerOrder.shortcut(event), let first = selectedIndices.first, marks[first].tool.isLayer else { return false }
        clearBarFocus?()
        reorder(order)
        return true
    }

    override func performKeyEquivalent(with event: NSEvent) -> Bool {
        handleSelectionKey(event) || super.performKeyEquivalent(with:event)
    }

    func dismissProperties() -> Bool { inspector.dismiss() }

    private func grips(_ box: CGRect) -> [CGPoint] {
        [box.minY, box.midY, box.maxY].flatMap { y in
            [box.minX, box.midX, box.maxX].map { x in CGPoint(x: x, y: y) }
        }
    }

    private func point(_ event: NSEvent) -> CGPoint {
        imagePoint(convert(event.locationInWindow, from: nil))
    }

    private func imagePoint(_ p: CGPoint) -> CGPoint {
        return CGPoint(x: max(0, min(area.width, (p.x - offset.x) / scale)),
                       y: max(0, min(area.height, (p.y - offset.y) / scale)))
    }

    private func checkpoint() {
        history.append((marks,selectedIndices,groupFrame))
        if history.count > MARK_HISTORY { history.removeFirst() }
        redoHistory.removeAll()
        needsDisplay = true
    }

    @objc func undoMark() {
        endInput()
        guard let prior = history.popLast() else { return }
        redoHistory.append((marks,selectedIndices,groupFrame))
        (marks,selectedIndices,groupFrame) = prior
        refreshStyle()
        needsDisplay = true
    }

    @objc func redoMark() {
        endInput()
        guard let next = redoHistory.popLast() else { return }
        history.append((marks,selectedIndices,groupFrame))
        (marks,selectedIndices,groupFrame) = next
        refreshStyle()
        needsDisplay = true
    }

    func append(_ mark: Mark) {
        guard marks.count < MAX_MARKS else { NSSound.beep(); return }
        checkpoint()
        if mark.tool.crops { marks.removeAll { $0.tool.crops }; hover = nil; pointer = nil }
        marks.append(mark)
        selection = nil
    }

    override func mouseDown(with event: NSEvent) {
        let p = point(event)
        if inspector.samplePending {
            inspector.acceptSample(sampleColor(at: p))
            return
        }
        if inspector.showingColor { _ = inspector.dismiss(); return }
        clearBarFocus?()
        endInput()
        window?.makeFirstResponder(self)
        duplicateOnDrag = event.modifierFlags.contains(.option)
        hover = nil
        pointer = nil
        defer {
            if isCapture && selectingRegion { trackSelection(event) }
        }
        needsDisplay = true
        if tool == .select && event.modifierFlags.contains(.shift) &&
            transformFrame?.objectGrip(at:p,scale:scale) == nil {
            if let index = object(at:p), marks[index].tool.isLayer {
                if let selection, !marks[selection].tool.isLayer { self.selection = nil }
                if selectedIndices.contains(index) { selectedIndices.remove(index) }
                else { selectedIndices.insert(index) }
                refreshStyle()
            } else {
                if let selection, !marks[selection].tool.isLayer { self.selection = nil }
                marquee = (p,selectedIndices,CGRect(origin:p,size:.zero))
            }
            return
        }
        if selectedIndices.count > 1, let index = selectedIndices.first, let frame = transformFrame {
            let grip = frame.objectGrip(at:p,scale:scale)
            if grip != nil || (event.clickCount == 1 && object(at:p).map(selectedIndices.contains) == true) {
                let group = MarkGroup(marks:marks,selected:selectedIndices,frame:frame)
                if grip == Mark.rotateGrip && event.clickCount == 2 {
                    if frame.rotation != 0 {
                        checkpoint()
                        group.turn(&marks,to:0)
                        groupFrame = frame
                        groupFrame?.rotation = 0
                    }
                    mouseMoved(with:event)
                    return
                }
                if let grip { setGripCursor(grip,for:frame,at:p) }
                groupDrag = group
                drag = (index,grip ?? GRIP_MOVE,frame,p)
                return
            }
        }
        if let selection, !(tool == .clone && event.modifierFlags.contains(.control)),
           let grip = marks[selection].objectGrip(at:p,scale:scale) {
            if grip == Mark.rotateGrip && event.clickCount == 2 {
                checkpoint()
                marks[selection].rotation = 0
                mouseMoved(with:event)
                return
            }
            setGripCursor(grip, for:marks[selection], at:p)
            drag = (selection, grip, marks[selection], p)
            return
        }
        let index = object(at: p)
        if let index, tool == .select || tool.crops || (selection == index && tool != .clone) ||
            (event.modifierFlags.contains(.control) && tool != .clone) || (tool.caption && marks[index].tool == tool) {
            selection = index
            refreshStyle(expand: event.clickCount == 2)
            if marks[index].tool.caption && (event.clickCount == 2 || tool == marks[index].tool) {
                beginInput(marks[index], index: index)
            } else { drag = (index, GRIP_MOVE, marks[index], p) }
            return
        }
        selection = nil
        refreshStyle()
        if let i = marks.lastIndex(where: { $0.tool.crops }) {
            let mark = marks[i]
            if let grip = mark.handle(at: p, tolerance: 6 / scale) {
                setGripCursor(grip, for:mark, at:p)
                drag = (i, grip, mark, p)
                return
            }
            if (tool == .select || tool == mark.tool) && mark.path().contains(p) {
                drag = (i, GRIP_MOVE, mark, p)
                return
            }
        }
        if tool == .select { return }
        guard marks.count < MAX_MARKS else { NSSound.beep(); return }
        var mark = Mark(tool: tool, points: [p, p], color: ink, width: weight)
        if tool.styled {
            mark.style = defaultStyle(for: tool)
            mark.color = mark.style.ink
            if !tool.caption { mark.width = mark.style.thickness }
        }
        switch tool {
        case .clone:
            if sample == nil || event.modifierFlags.contains(.control) {
                sample = p
                needsDisplay = true
                return
            }
            mark.source = sample
        case .step:
            mark.text = String((marks.compactMap { $0.tool == .step ? Int($0.text) : nil }.max() ?? 0) + 1)
            append(mark.refit(anchoredAt: 0, in: crop?.rect ?? area))
            selection = marks.indices.last
            return
        case .text, .speech:
            beginInput(mark)
            return
        case .emoji:
            guard marks.count < MAX_MARKS else { NSSound.beep(); return }
            mark.text = mark.style.symbol
            mark.fitLabel(in: crop?.rect ?? area)
            mark.move(by: CGPoint(x: p.x - mark.rect.midX, y: p.y - mark.rect.midY))
            mark.fitLabel(in: crop?.rect ?? area)
            append(mark)
            selection = marks.indices.last
            return
        case .cursor:
            mark.points = mark.style.cursor.bounds(at: p, height: mark.style.size)
            append(mark.translated(by: .zero, in: area))
            selection = marks.indices.last
            return
        case .image:
            let panel = NSOpenPanel()
            panel.allowedContentTypes = [.image]
            let level = window?.level
            if isCapture { window?.level = .normal }
            defer { if let level { window?.level = level } }
            guard panel.runModal() == .OK, let url = panel.url, let image = NSImage(contentsOf: url) else { return }
            place(image, at: p)
            return
        default: break
        }
        if isCapture && tool.crops { mark.points = [rounded(p), rounded(p)] }
        draft = mark
    }

    func place(_ image: NSImage, at point: CGPoint) {
        guard image.size.width > 0, image.size.height > 0, marks.count < MAX_MARKS else { return }
        // Keep one budget across the current document and the undo/redo stacks.
        var seen = Set<ObjectIdentifier>()
        var bytes: Double = 0
        func account(_ layers:[Mark]) {
            for layer in layers {
                if let picture = layer.picture, seen.insert(ObjectIdentifier(picture)).inserted {
                    bytes += imageCost(picture)
                }
            }
        }
        account(marks)
        for snapshot in history { account(snapshot.marks) }
        for snapshot in redoHistory { account(snapshot.marks) }
        guard seen.count < 64, bytes + imageCost(image) <= 128*1024*1024 else { NSSound.beep(); return }
        let limit = crop?.rect ?? area
        let factor = min(1, limit.width / image.size.width, limit.height / image.size.height)
        let size = CGSize(width: image.size.width * factor, height: image.size.height * factor)
        let x = max(limit.minX, min(point.x, limit.maxX-size.width))
        let y = min(limit.maxY, max(point.y, limit.minY+size.height))
        let start = CGPoint(x: x, y: y), end = CGPoint(x: x+size.width, y: y-size.height)
        append(Mark(tool: .image, points: [start, end], color: ink, width: weight,
                    style: defaultStyle(for: .image), picture: image))
        selection = marks.indices.last
        refreshStyle()
    }

    private func imageCost(_ image: NSImage) -> Double {
        let pixels = image.representations.map { Double($0.pixelsWide) * Double($0.pixelsHigh) }.max() ?? 0
        return 4 * max(pixels, image.size.width * image.size.height)
    }

    private func rounded(_ point: CGPoint) -> CGPoint {
        CGPoint(x: point.x.rounded(), y: point.y.rounded())
    }

    private func trackSelection(_ event: NSEvent) {
        let local = convert(event.locationInWindow, from: nil)
        selectionPointerChanged?(local)
        pointer = CGPoint(x: min(bounds.maxX, max(bounds.minX, local.x)),
                          y: min(bounds.maxY, max(bounds.minY, local.y)))
    }

    override func mouseDragged(with event: NSEvent) {
        if isCapture && selectingRegion { trackSelection(event) }
        var p = point(event)
        // A freehand stroke only changes the last cap and the new segment.
        let strokeStart = draft?.tool == .freehand ? draft?.points.last : nil
        let previous = strokeStart == nil && draft?.tool.crops == false ? draft?.rect : nil
        if let marquee {
            let rect = CaptureGeometry.region(from:marquee.origin,to:p,in:area)
            self.marquee?.rect = rect
            selectedIndices = marquee.initial.union(IndexSet(marks.indices.filter {
                marks[$0].tool.isLayer && !marks[$0].locked && rect.contains(marks[$0].visualBounds)
            }))
            needsDisplay = true
            return
        }
        if var drag {
            var delta = CGPoint(x: p.x-drag.origin.x, y: p.y-drag.origin.y)
            guard moving || abs(delta.x) >= 0.5 || abs(delta.y) >= 0.5 else { return }
            if !moving {
                if duplicateOnDrag && drag.grip == GRIP_MOVE && drag.mark.tool.isLayer &&
                    marks.count + selectedIndices.count > MAX_MARKS { return }
                checkpoint()
                moving = true
                if drag.grip == GRIP_MOVE && drag.mark.tool.isLayer {
                    if duplicateOnDrag && marks.count + selectedIndices.count <= MAX_MARKS {
                        let start = marks.count
                        let copies = selectedIndices.map { marks[$0] }
                        marks += copies
                        selectedIndices = IndexSet(integersIn:start..<marks.count)
                        drag.index = start
                        self.drag = drag
                        if copies.count > 1 { groupDrag = MarkGroup(marks:marks,selected:selectedIndices,frame:drag.mark) }
                    }
                    if styleStore?.bool(forKey:"SmartGuides") == true {
                        snapRects = [crop?.rect ?? area] + marks.indices.compactMap {
                            marks[$0].tool.isLayer && !selectedIndices.contains($0) ? marks[$0].visualBounds : nil
                        }
                    }
                }
            }
            if !snapRects.isEmpty {
                let box = drag.mark.visualBounds.offsetBy(dx:delta.x,dy:delta.y)
                var x = SYSnap(offset:0,guide:0,tolerance:4/scale,active:0), y = x
                if !event.modifierFlags.contains(.control) {
                    for other in snapRects {
                        x = sySnapAxis(x,box.minX,box.width,other.minX,other.width)
                        y = sySnapAxis(y,box.minY,box.height,other.minY,other.height)
                    }
                }
                guides = (x,y)
                delta.x += x.offset
                delta.y += y.offset
                p.x += x.offset
                p.y += y.offset
            }
            let ratio = event.modifierFlags.contains(.shift) ? 1 : drag.mark.tool.crops ? frameRatio : 0
            if let groupDrag {
                let frame = groupDrag.transform(&marks,grip:drag.grip,start:drag.origin,end:p,snap:ratio == 1,in:area)
                groupFrame = frame
                if drag.grip == Mark.rotateGrip {
                    RotationCursor.at(drag.mark.cornerAngle(at:drag.origin) + frame.rotation - drag.mark.rotation).set()
                }
                needsDisplay = true
                return
            }
            switch drag.grip {
            case GRIP_MOVE: marks[drag.index] = drag.mark.translated(by: delta, in: area)
            case Mark.rotateGrip:
                let rotated = drag.mark.rotated(from:drag.origin,to:p,snap:event.modifierFlags.contains(.shift))
                marks[drag.index] = rotated
                RotationCursor.at(drag.mark.cornerAngle(at:drag.origin) + rotated.rotation - drag.mark.rotation).set()
            default:
                marks[drag.index] = drag.mark.resized(grip: drag.grip, delta: delta, ratio: ratio, in: area)
                if drag.grip < 0 { setGripCursor(drag.grip, for:marks[drag.index], at:p) }
            }
        } else if let start = draft?.points.first {
            if tool == .freehand || tool == .regionFreehand {
                if (draft?.points.count ?? 0) < MARK_PATH && draft?.points.last != p { draft?.points.append(p) }
            } else {
                if tool.crops {
                    let origin = SYPoint(x: Int32(start.x), y: Int32(start.y))
                    let end = SYPoint(x: Int32(p.x.rounded()), y: Int32(p.y.rounded()))
                    let adjusted = syFitRatio(origin, end, event.modifierFlags.contains(.shift) ? 1 : Int32(frameRatio))
                    p = CGPoint(x: Int(adjusted.x), y: Int(adjusted.y))
                } else if event.modifierFlags.contains(.shift) {
                    let dx = p.x - start.x, dy = p.y - start.y
                    if tool == .line || tool == .arrow {
                        p = Mark.snap(start, p)
                    } else {
                        let size = min(abs(dx), abs(dy))
                        p = CGPoint(x: start.x + (dx < 0 ? -size : size), y: start.y + (dy < 0 ? -size : size))
                    }
                }
                draft?.points[1] = p
            }
        }
        if let strokeStart, let draft, let end = draft.points.last {
            let margin = 2 * draft.width * scale + 4
            let segment = CGRect(x:min(strokeStart.x,end.x)*scale + offset.x,
                                 y:min(strokeStart.y,end.y)*scale + offset.y,
                                 width:abs(end.x-strokeStart.x)*scale,height:abs(end.y-strokeStart.y)*scale)
            setNeedsDisplay(segment.insetBy(dx:-margin,dy:-margin))
        } else if let previous, let draft, !draft.tool.crops, draft.tool != .spotlight {
            let padding = 6 * draft.width + 3 / scale
            let rect = previous.union(draft.rect).insetBy(dx: -padding, dy: -padding)
            setNeedsDisplay(rect.applying(CGAffineTransform(translationX: offset.x, y: offset.y)
                .scaledBy(x: scale, y: scale)))
        } else {
            needsDisplay = true
        }
    }

    override func mouseUp(with event: NSEvent) {
        if marquee != nil {
            mouseDragged(with:event)
            marquee = nil
            refreshStyle()
            needsDisplay = true
            return
        }
        if draft != nil || drag != nil { mouseDragged(with: event) }
        if isCapture && selectingRegion {
            pointer = nil
            selectionPointerChanged?(nil)
            needsDisplay = true
        }
        if moving, let drag, drag.grip != GRIP_MOVE, !drag.mark.tool.crops {
            refreshStyle()
        }
        let transformed = drag != nil && drag?.grip != GRIP_MOVE
        let adjustedCrop = drag?.mark.tool.crops == true
        drag = nil
        if adjustedCrop { updateBarPosition() }
        groupDrag = nil
        if !snapRects.isEmpty { snapRects = []; guides = (SYSnap(),SYSnap()); needsDisplay = true }
        moving = false
        if transformed {
            needsDisplay = true
            mouseMoved(with:event)
        }
        guard var mark = draft else { return }
        draft = nil
        if isCapture, mark.tool == .regionRectangle, mark.rect.width < 2, mark.rect.height < 2,
           let target = targets.first(where: { $0.contains(mark.points[0]) }) {
            mark = Mark(tool: .regionRectangle, points: [target.origin, CGPoint(x: target.maxX, y: target.maxY)],
                        color: ink, width: weight)
        }
        if !mark.tool.crops && mark.rect.width < 1 && mark.rect.height < 1 {
            let line = mark.tool == .arrow || mark.tool == .line
            let p = mark.points[0]
            mark.points = [p, CGPoint(x: p.x + (line ? 60 : 72), y: p.y - (line ? 0 : 44))]
            if mark.tool == .freehand { mark.points[1] = CGPoint(x: p.x+2,y: p.y) }
            mark = mark.translated(by: .zero, in: area)
        }
        let box = mark.rect
        if box.width >= 2 && box.height >= 2 || ([.line, .arrow, .freehand].contains(mark.tool) && max(box.width, box.height) >= 2) {
            let immediate = quick && !space && marks.isEmpty && mark.tool.crops
            append(mark)
            if !mark.tool.crops { selection = marks.indices.last }
            if immediate && canExport { finish?() }
        }
        needsDisplay = true
    }

    override func keyUp(with event: NSEvent) {
        if event.keyCode == 49 { space = false } else { super.keyUp(with: event) }
    }

    override func keyDown(with event: NSEvent) {
        let code = event.keyCode
        if isCapture, code == 46, tool.crops || selectingRegion,
           event.modifierFlags.intersection([.command, .control, .option]).isEmpty {
            if !event.isARepeat { magnifier.toggle() }
            return
        }
        if handleSelectionKey(event) { return }
        if let marquee {
            if code == 53 { selectedIndices = marquee.initial; self.marquee = nil; refreshStyle(); needsDisplay = true }
            return
        }
        if code == 53 && dismissProperties() { return }
        if code == 53 && selectedIndices.count > 1 && drag == nil {
            selection = nil
            refreshStyle()
            needsDisplay = true
            return
        }
        if draft == nil && drag == nil && toolbarKey?(event) == true { return }
        if code == 49 { space = true; return }
        if code == 53 { if let cancel { cancel() } else { window?.performClose(nil) }; return }
        guard draft == nil, drag == nil else { return }
        let shift = event.modifierFlags.contains(.shift)
        if (123...126).contains(code), selectedIndices.count > 1, let frame = transformFrame {
            let distance: CGFloat = shift ? 10 : 1
            let delta = CGPoint(x:code == 123 ? -distance : code == 124 ? distance : 0,
                                y:code == 125 ? -distance : code == 126 ? distance : 0)
            let step = MarkGroup.offset(for:frame.visualBounds,delta:delta,in:area)
            guard step != .zero else { return }
            if !event.isARepeat || history.isEmpty { checkpoint() }
            for i in selectedIndices { marks[i].move(by:step) }
            groupFrame?.move(by:step)
            needsDisplay = true
            return
        }
        if (123...126).contains(code), let index = selection ?? marks.lastIndex(where: { $0.tool.crops }) {
            let mark = marks[index]
            let first = !shift && (event.modifierFlags.contains(.control) || event.modifierFlags.contains(.command))
            let distance: CGFloat = shift && !mark.tool.crops ? 10 : 1
            let delta = CGPoint(x: code == 123 ? -distance : code == 124 ? distance : 0,
                                y: code == 125 ? -distance : code == 126 ? distance : 0)
            let next: Mark
            if mark.tool.crops && (first || shift) {
                let grip = first ? (delta.x == 0 ? GRIP_TOP : GRIP_LEFT) : (delta.x == 0 ? GRIP_BOTTOM : GRIP_RIGHT)
                next = mark.resized(grip: grip, delta: delta, ratio: 0, in: area)
            } else { next = mark.translated(by: delta, in: area) }
            if next.points != mark.points {
                if !event.isARepeat || history.isEmpty { checkpoint() }
                marks[index] = next
                needsDisplay = true
            }
            return
        }
        if event.modifierFlags.contains(.command) {
            switch code {
            case 6: if shift { redoMark() } else { undoMark() }
            case 16: redoMark()
            case 2:
                if selectedIndices.count > 1, let frame = transformFrame {
                    guard marks.count + selectedIndices.count <= MAX_MARKS else { NSSound.beep(); return }
                    let step = MarkGroup.offset(for:frame.visualBounds,delta:CGPoint(x:12,y:-12),in:area)
                    checkpoint()
                    let start = marks.count
                    for i in selectedIndices {
                        var mark = marks[i]
                        mark.move(by:step)
                        marks.append(mark)
                    }
                    selectedIndices = IndexSet(integersIn:start..<marks.count)
                    groupFrame = frame
                    groupFrame?.move(by:step)
                    refreshStyle()
                } else if let selection {
                    guard marks.count < MAX_MARKS else { NSSound.beep(); return }
                    let copy = marks[selection].translated(by: CGPoint(x: 12, y: -12), in: area)
                    append(copy)
                    self.selection = marks.indices.last
                    refreshStyle()
                }
            case 9:
                if let image = NSImage(pasteboard: .general) {
                    let mouse = convert(window?.mouseLocationOutsideOfEventStream ?? .zero, from: nil)
                    place(image, at: CGPoint(x: (mouse.x-offset.x)/scale, y: (mouse.y-offset.y)/scale))
                }
            case 13: window?.performClose(nil)
            default: super.keyDown(with: event)
            }
        } else if code == 36 || code == 76 {
            if event.isARepeat { return }
            if isCapture && !hasCrop { selectTool?(.regionRectangle) }
            else { finish?() }
        } else if code == 15, !hasCrop, let box = previousRegion, area.contains(box) {
            selectTool?(.regionRectangle)
            append(Mark(tool: .regionRectangle, points: [box.origin,CGPoint(x: box.maxX,y: box.maxY)], color: ink,width: weight))
        } else if code == 51 || code == 117, !selectedIndices.isEmpty {
            checkpoint()
            for index in selectedIndices.reversed() { marks.remove(at:index) }
            self.selection = nil
            refreshStyle()
        } else {
            let keys: [UInt16: Tool] = [1: .regionRectangle, 9: .select, 0: .arrow, 35: .freehand,
                                        17: .text, 14: .eraser, 11: .blur]
            if let tool = keys[code] { selectTool?(tool) } else { super.keyDown(with: event) }
        }
    }

    override func draw(_ dirtyRect: NSRect) {
        guard let context = NSGraphicsContext.current?.cgContext else { return }
        context.saveGState()
        context.translateBy(x: offset.x, y: offset.y)
        context.scaleBy(x: scale, y: scale)
        context.clip(to: area)
        let region = draft?.tool.crops == true ? draft : crop
        var hint: CGRect?
        context.draw(nativeImage, in:area)
        if let region {
            shade(region.path(), in:context)
        } else if isCapture {
            if let hover {
                shade(NSBezierPath(rect:hover), in:context)
            } else {
                NSColor.black.withAlphaComponent(dimming * 0.25 / 0.52).setFill()
                area.fill()
            }
        }
        paintAnnotations(in:context, draft:draft)
        if guides.x.active != 0 || guides.y.active != 0 {
            NSColor.systemPink.setFill()
            if guides.x.active != 0 { CGRect(x:guides.x.guide,y:0,width:1/scale,height:area.height).fill() }
            if guides.y.active != 0 { CGRect(x:0,y:guides.y.guide,width:area.width,height:1/scale).fill() }
        }
        if isCapture {
            if let region { hint = drawFrame(region) }
            else if let hover {
                NSColor.systemCyan.setStroke()
                let frame = NSBezierPath(rect: hover)
                frame.lineWidth = 2 / scale
                frame.stroke()
                hint = drawHint("\(Int(hover.width)) × \(Int(hover.height)) px", x: hover.minX+8/scale, y: hover.maxY-30/scale)
            } else if marks.isEmpty && draft == nil && editing == nil {
                let message = previousRegion == nil ? "Выделите область   ·   Shift — квадрат   ·   Esc — отмена"
                    : "Выделите область   ·   R — предыдущая область   ·   Esc — отмена"
                hint = drawHint(message, x: area.midX - 185 / scale, y: area.midY)
            }
        }
        if let marquee {
            NSColor.systemCyan.withAlphaComponent(0.12).setFill()
            marquee.rect.fill()
            NSColor.systemCyan.setStroke()
            let outline = NSBezierPath(rect:marquee.rect)
            outline.lineWidth = 1/scale
            outline.stroke()
        }
        if let mark = transformFrame {
            if selectedIndices.count > 1 {
                NSColor.systemCyan.withAlphaComponent(0.85).setStroke()
                for index in selectedIndices {
                    let path = marks[index].rotatedBox
                    path.lineWidth = 1/scale
                    path.setLineDash([3/scale,3/scale],count:2,phase:0)
                    path.stroke()
                }
            }
            context.saveGState()
            context.concatenate(mark.transform)
            let box = NSBezierPath(rect: mark.rect.insetBy(dx: -2/scale, dy: -2/scale))
            box.lineWidth = 1/scale
            NSColor.systemCyan.setStroke()
            box.stroke()
            for (center, _) in mark.handles {
                let handle = NSBezierPath(ovalIn: CGRect(origin: center, size: .zero).insetBy(dx: -4/scale,dy: -4/scale))
                handle.lineWidth = 1/scale
                NSColor.white.setFill()
                handle.fill()
                handle.stroke()
            }
            context.restoreGState()
            if drag?.grip == Mark.rotateGrip && moving {
                let p = mark.visualBounds
                let degrees = Int((-mark.rotation * 180 / .pi).rounded())
                drawHint("\(degrees)°",x:p.midX-12/scale,y:p.minY > 34/scale ? p.minY-26/scale : p.maxY+12/scale)
            }
        }
        if let sample {
            NSColor.systemOrange.setStroke()
            NSBezierPath(ovalIn: CGRect(x: sample.x - 5, y: sample.y - 5, width: 10, height: 10)).stroke()
        }
        context.restoreGState()
        if isCapture, magnifier, let pointer {
            let lens = loupe.frame(at: pointer, in: bounds, bar: barFrame, hint: hint)
            if lens.intersects(dirtyRect) {
                let sample = imagePoint(pointer).applying(CGAffineTransform(scaleX:density,y:density))
                loupe.draw(nativeImage, pixel: sample, in: lens, context: context)
            }
        }
    }

    @discardableResult
    private func drawHint(_ text: String, x: CGFloat, y: CGFloat) -> CGRect {
        let label = NSAttributedString(string: text, attributes: [
            .font: NSFont.monospacedDigitSystemFont(ofSize: 12 / scale, weight: .medium), .foregroundColor: NSColor.white
        ])
        let size = label.size(), margin = 10 / scale
        let p = CGPoint(x: max(margin, min(x, area.width - size.width - margin)),
                        y: max(margin, min(y, area.height - size.height - margin)))
        let box = CGRect(origin: p, size: size).insetBy(dx: -8 / scale, dy: -5 / scale)
        NSColor(white: 0.08, alpha: 0.95).setFill()
        NSBezierPath(roundedRect: box, xRadius: 5 / scale, yRadius: 5 / scale).fill()
        label.draw(at: p)
        return box.applying(CGAffineTransform(translationX: offset.x, y: offset.y).scaledBy(x: scale, y: scale))
    }

    private func drawFrame(_ mark: Mark) -> CGRect {
        let box = mark.rect, unit = 1 / scale
        let path = mark.path()
        NSColor.systemCyan.setStroke()
        path.lineWidth = unit
        path.stroke()
        if draft?.tool.crops != true {
            for (i, point) in grips(box).enumerated() where i != 4 {
                let grip = NSBezierPath(ovalIn: CGRect(origin: point, size: .zero).insetBy(dx: -5 * unit, dy: -5 * unit))
                NSColor.white.setFill()
                grip.fill()
                NSColor.black.withAlphaComponent(0.5).setStroke()
                grip.lineWidth = unit * 0.6
                grip.stroke()
            }
        }
        let size = RetinaScale.size(box.integral.size,at:outputFactor)
        let source = "\(Int(size.width)) × \(Int(size.height))"
        let label: String
        if let output = CaptureFiles.outputSize(size,percent:exportScale) {
            let dimensions = exportScale == 100 ? source : "\(source) → \(Int(output.width)) × \(Int(output.height))"
            label = quickSelection && !space ? "\(dimensions) px" : "\(dimensions) px    ·    Enter — готово"
        } else {
            label = "\(source) px    ·    Уменьшите область или масштаб"
        }
        return drawHint(label, x: box.minX + 6 * unit, y: box.minY > 38 * unit ? box.minY - 30 * unit : box.minY + 12 * unit)
    }

    func result() throws -> CGImage {
        try renderExport(percent:100,filter:0).image
    }

    // Keep a plain crop on the fast path. When layers exist, draw their
    // geometry and text directly in output pixels, without an intermediate
    // flattened image. The captured background still has its original detail.
    func renderExport(percent:Int, filter:Int) throws -> (image:CGImage, remainingScale:Int) {
        endInput()
        let crop = marks.last { $0.tool.crops }
        let rect = (crop?.rect ?? area).integral.intersection(area)
        guard !rect.isEmpty else { throw CaptureFailure.pngEncoding }
        if marks.isEmpty, outputFactor == density { return (nativeImage,percent) }
        let pixels = CGRect(x:rect.minX*density,y:(area.height-rect.maxY)*density,
                            width:rect.width*density,height:rect.height*density)
        if marks.count == 1, crop?.tool == .regionRectangle, outputFactor == density,
           let raw = nativeImage.cropping(to:pixels) { return (raw,percent) }
        guard let size = CaptureFiles.outputSize(nativeSelectionSize,percent:percent) else { throw CocoaError(.fileReadTooLarge) }
        guard let context = CGContext(data: nil, width: Int(size.width), height: Int(size.height), bitsPerComponent: 8,
                                      bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else {
            throw CaptureFailure.pngEncoding
        }
        NSGraphicsContext.saveGraphicsState()
        defer { NSGraphicsContext.restoreGraphicsState() }
        NSGraphicsContext.current = NSGraphicsContext(cgContext: context, flipped: false)
        context.scaleBy(x:size.width/rect.width, y:size.height/rect.height)
        context.translateBy(x: -rect.minX, y: -rect.minY)
        crop?.path().addClip()
        if percent > 100 || outputFactor < density {
            context.saveGState()
            context.interpolationQuality = outputFactor < density ? .high : CaptureFiles.interpolation(filter)
            // Sampling outside a crop could expose the colour of excluded pixels.
            guard let background = nativeImage.cropping(to:pixels) else { throw CaptureFailure.pngEncoding }
            context.draw(background,in:rect)
            context.restoreGState()
        } else { context.draw(nativeImage, in:area) }
        paintAnnotations(in:context)
        guard let image = context.makeImage() else { throw CaptureFailure.pngEncoding }
        return (image,100)
    }

    // The editor's crop mask is below this pass. Spotlight is a fixed
    // overlay above all movable marks, including one currently being drawn.
    private func paintAnnotations(in context: CGContext, draft: Mark? = nil) {
        let clip = context.boundingBoxOfClipPath
        for (index, mark) in marks.enumerated() where mark.tool.isLayer && index != editingIndex {
            // Don’t rerun Core Image on unaffected regions during pointer moves.
            if [.blur,.pixelate,.eraser].contains(mark.tool) && !mark.visualBounds.intersects(clip) { continue }
            draw(mark, in: context)
        }
        if let draft, draft.tool.isLayer { draw(draft, in:context) }
        paintSpotlights(in:context, draft:draft?.tool == .spotlight ? draft : nil)
    }

    private func paintSpotlights(in context: CGContext, draft: Mark?) {
        let lights = marks.lazy.filter { $0.tool == .spotlight }
        guard let first = lights.first ?? draft else { return }

        // Rotation preserves the winding of each rectangle. Subtract their
        // union once so overlapping openings never darken each other.
        let openings = CGMutablePath()
        for light in lights { openings.addRect(light.rect, transform:light.transform) }
        if let draft, !draft.rect.isEmpty { openings.addRect(draft.rect, transform:draft.transform) }
        guard !openings.isEmpty else { return }
        let mask = CGPath(rect:area, transform:nil).subtracting(openings, using:.winding)
        context.saveGState()
        context.setFillColor(gray:0, alpha:first.style.strength / 50)
        context.addPath(mask)
        context.fillPath()
        context.restoreGState()
    }

    private func shade(_ path: NSBezierPath, in context: CGContext) {
        let mask = NSBezierPath(rect: area)
        mask.append(path)
        mask.windingRule = .evenOdd
        NSColor.black.withAlphaComponent(dimming).setFill()
        mask.fill()
    }

    private func draw(_ mark: Mark, in context: CGContext) {
        var box = mark.tool == .freehand && mark.rotation == 0 ? .zero : mark.rect
        context.saveGState()
        defer { context.restoreGState() }
        if mark.rotation != 0 {
            switch mark.tool {
            case .blur,.pixelate,.eraser,.magnify:
                // Rotate only the mask. Keep the sampled image in screen coordinates.
                mark.rotatedBox.addClip()
                box = mark.visualBounds.integral
            default: context.concatenate(mark.transform)
            }
        }
        let style = mark.style
        mark.color.set()
        if mark.tool == .emoji { context.setAlpha(style.opacity) }
        func stroke(_ path: NSBezierPath, color: NSColor) {
            guard mark.width > 0 else { return }
            color.setStroke()
            path.lineWidth = mark.width
            path.lineCapStyle = .round
            path.lineJoinStyle = .round
            if style.dash > 0 {
                let unit = max(1,mark.width)
                path.setLineDash([style.dash == 1 ? 3*unit : 0.1, 2.2*unit], count: 2, phase: 0)
            }
            path.stroke()
        }
        switch mark.tool {
        case .regionRectangle, .regionEllipse, .regionFreehand, .select, .spotlight: break
        case .rectangle, .ellipse, .line, .arrow, .freehand:
            let path = mark.tool == .rectangle
                ? NSBezierPath(roundedRect: box, xRadius: style.radius, yRadius: style.radius) : mark.path()
            if mark.tool == .rectangle || mark.tool == .ellipse {
                mark.style.fill.setFill()
                path.fill()
            }
            if mark.tool == .arrow {
                let head = mark.points[1], tail = mark.points[0]
                let angle = atan2(head.y - tail.y, head.x - tail.x)
                for sign: CGFloat in [-1, 1] {
                    path.move(to: head)
                    path.line(to: CGPoint(x: head.x - 5 * mark.width * cos(angle + sign * 0.5),
                                          y: head.y - 5 * mark.width * sin(angle + sign * 0.5)))
                }
            }
            stroke(path, color: mark.color)
        case .text, .speech, .emoji:
            style.fill.setFill()
            NSBezierPath(roundedRect: box, xRadius: style.radius, yRadius: style.radius).fill()
            if mark.tool == .speech {
                let tail = NSBezierPath()
                let x = box.minX + min(box.width/3,style.size)
                tail.move(to: CGPoint(x: x-6, y: box.minY))
                tail.line(to: CGPoint(x: x-10, y: box.minY-min(30,style.size/2)))
                tail.line(to: CGPoint(x: x+8, y: box.minY))
                tail.close()
                tail.fill()
            }
            let origin = CGPoint(x: box.minX + style.padding.width, y: box.minY + style.padding.height)
            if mark.tool.caption { mark.drawCaption(in:box,context:context) }
            else { mark.label().draw(at:origin) }
        case .step:
            let circle = NSBezierPath(ovalIn: box)
            style.fill.setFill()
            circle.fill()
            stroke(circle, color: style.outline)
            let text = mark.label()
            text.draw(at: CGPoint(x: box.midX - text.size().width / 2, y: box.midY - text.size().height / 2))
        case .image:
            mark.picture?.draw(in: box, from: .zero, operation: .sourceOver, fraction: style.opacity)
        case .cursor:
            if let cursor = style.cursor.system {
                cursor.image.draw(in: box, from: .zero, operation: .sourceOver, fraction: 1)
                break
            }
            let arrow = NSBezierPath()
            arrow.move(to: CGPoint(x: box.minX, y: box.maxY))
            for (x,y) in [(0.02,0.82),(0.29,0.63),(0.53,1.0),(0.73,0.91),(0.49,0.55),(0.88,0.51)] {
                arrow.line(to: CGPoint(x: box.minX + box.width*x, y: box.maxY - box.height*y))
            }
            arrow.close()
            style.fill.setFill()
            arrow.fill()
            stroke(arrow, color: style.ink)
        case .highlight: mark.color.setFill(); box.fill()
        case .clone:
            if let sample = mark.source {
                let source = CGRect(x: sample.x, y: sample.y-box.height, width: box.width, height: box.height)
                base.draw(in: box, from: source, operation: .sourceOver, fraction: style.opacity)
            }
        case .magnify:
            let factor = 10/(10+style.strength)
            let source = box.insetBy(dx: box.width*(1-factor)/2, dy: box.height*(1-factor)/2)
            base.draw(in: box, from: source, operation: .sourceOver, fraction: 1)
            stroke(mark.rotatedBox, color: style.ink)
        case .blur, .pixelate, .eraser:
            guard !box.isEmpty else { return }
            // Upgrading the source clears this cache. Rotation only changes the
            // clipping mask above; the sampled pixels depend on the final box.
            let key = "\(mark.tool.rawValue)/\(box.minX)/\(box.minY)/\(box.width)/\(box.height)/\(style.strength)" as NSString
            if let cached = effects.object(forKey:key) {
                context.draw(cached,in:box)
                return
            }
            let input = filterSource
            let extent = box.applying(CGAffineTransform(scaleX:density,y:density))
            let output: CIImage
            if mark.tool == .eraser {
                output = input.applyingFilter("CIAreaAverage", parameters: [kCIInputExtentKey: CIVector(cgRect: extent)])
            } else if mark.tool == .blur {
                output = input.clampedToExtent().applyingGaussianBlur(sigma: style.strength*density).cropped(to: extent)
            } else {
                output = input.applyingFilter("CIPixellate", parameters: [kCIInputScaleKey: max(2,style.strength)*density, kCIInputCenterKey: CIVector(x: extent.minX,y: extent.maxY)]).cropped(to: extent)
            }
            if let result = Self.filters.createCGImage(output, from: output.extent) {
                let bytes = result.bytesPerRow * result.height
                if bytes <= 8 * 1024 * 1024 { effects.setObject(result,forKey:key,cost:bytes) }
                context.draw(result, in: box)
            }
        }
    }
}

extension MarkCanvas {
    private var styleTool: Tool {
        if let editing { return editing.tool }
        if let selection { return marks[selection].tool }
        return tool
    }

    private func defaultStyle(for type: Tool) -> MarkStyle {
        // The current document (including undo/redo) owns the shared dim level.
        if type == .spotlight, let light = marks.first(where: { $0.tool == .spotlight }) { return light.style }
        if let saved = styles[type] { return saved }
        var style = MarkStyle()
        style.ink = ink
        if type.caption { style.radius = 7; style.ink = .white }
        if type == .text { style.outline = .black }
        if type == .speech || type == .step { style.ink = .white; style.fill = ink }
        if type == .step { style.size = 20 }
        if type == .cursor { style.ink = .black; style.fill = .white; style.size = 32 }
        if type == .highlight { style.ink = NSColor.yellow.withAlphaComponent(0.51) }
        if type == .spotlight { style.strength = 27 }
        if type == .emoji { style.size = 64; style.bold = false; style.face = "AppleColorEmoji" }
        if !type.caption { style.thickness = weight }
        if type == .cursor || type == .magnify { style.thickness = 2 }
        if type.styled { style.restore(for: type, from: styleStore) }
        return style
    }

    private func refreshStyle(expand: Bool = false) {
        let type = styleTool
        let style = editing?.style ?? selection.map { marks[$0].style } ?? defaultStyle(for: type)
        if type.styled && inspector.superview == nil { addSubview(inspector) }
        inspector.show(type, style, expand: expand)
        swatchChanged?(type.styled ? style.ink : ink)
    }

    func showPalette() -> Bool {
        guard styleTool.styled else { return false }
        inspector.palette()
        return true
    }

    func changeDrawing(color: NSColor? = nil, width: CGFloat? = nil) {
        if let color { ink = color }
        if let width { weight = width }
        let type = styleTool
        guard type.styled && type != .emoji else { return }
        var style = editing?.style ?? selection.map { marks[$0].style } ?? defaultStyle(for: type)
        if let color { style.ink = color }
        if let width { style.thickness = width }
        applyStyle(style)
        refreshStyle()
    }

    func applyStyle(_ style: MarkStyle, continuing: Bool = false, persist: Bool = true) {
        let type = styleTool
        styles[type] = style
        if persist { style.save(for: type, to: styleStore) }
        swatchChanged?(style.ink)
        if type == .spotlight {
            guard marks.contains(where: { $0.tool == .spotlight && $0.style.strength != style.strength }) else { return }
            if !continuing { checkpoint() }
            for i in marks.indices where marks[i].tool == .spotlight { marks[i].style.strength = style.strength }
        } else if editing != nil {
            editing?.style = style
            updateInput(restyle: true)
        } else if let selection, marks[selection].tool == type {
            var mark = marks[selection]
            if type == .emoji, tool == .emoji, mark.style.symbol != style.symbol {
                // Picking another stamp prepares the next click. Select mode edits a placed stamp.
                self.selection = nil
            } else {
                if !continuing { checkpoint() }
                if type == .cursor && (mark.style.cursor != style.cursor || mark.style.size != style.size) {
                    let point = mark.style.cursor.hotSpot(in: mark.rect)
                    mark.points = style.cursor.bounds(at: point, height: style.size)
                    mark = mark.translated(by: .zero, in: area)
                }
                mark.style = style
                mark.color = style.ink
                if !type.caption { mark.width = style.thickness }
                if type == .emoji { mark.text = style.symbol }
                if type.caption { mark.fitLabel(in: crop?.rect ?? area) }
                if type == .step || type == .emoji { mark = mark.refit(anchoredAt: 0, in: crop?.rect ?? area) }
                marks[selection] = mark
            }
        }
        needsDisplay = true
    }

    func positionInspector() {
        guard inspector.superview != nil, !inspector.isHidden else { return }
        let width = inspector.frame.width, height = inspector.frame.height
        let anchor = barFrame ?? CGRect(x: 0, y: bounds.height, width: bounds.width, height: 0)
        // Anchor horizontally to the selected button, vertically to the entire
        // bar so the inspector never covers the second row on smaller screens.
        let center = anchorButton.map { convert($0.bounds, from: $0).midX } ?? anchor.midX
        let x = max(2, min(bounds.width - width - 2, center - width/2))
        let below = anchor.minY - height - 5
        let above = anchor.maxY + 5
        let y = below >= 0 || anchor.minY >= bounds.height - anchor.maxY ? max(0,below) : min(bounds.height-height, above)
        inspector.setFrameOrigin(CGPoint(x: x.rounded(), y: max(0, y.rounded())))
    }

    override func layout() {
        super.layout()
        if zoom > 1 { constrainPan() }
        positionInspector()
        if input != nil { updateInput(restyle: true) }
    }

    func restoreFocus() { window?.makeFirstResponder(input ?? self as NSView) }

    private func beginInput(_ mark: Mark, index: Int? = nil) {
        editing = mark
        editingIndex = index
        selection = nil
        let field = CaptionInput(frame: .zero)
        field.textContainer?.replaceLayoutManager(CaptionLayout())
        input = field
        field.isRichText = false
        field.allowsUndo = true
        field.isAutomaticQuoteSubstitutionEnabled = false
        field.isAutomaticDashSubstitutionEnabled = false
        field.isHorizontallyResizable = false
        field.isVerticallyResizable = false
        field.textContainer?.widthTracksTextView = false
        field.textContainer?.containerSize = NSSize(width: 1_000_000, height: 1_000_000)
        field.textContainer?.lineFragmentPadding = 0
        field.drawsBackground = false
        field.wantsLayer = true
        field.layer?.borderWidth = 1
        field.layer?.borderColor = NSColor.systemCyan.cgColor
        field.toolTip = "Enter — применить · Shift + Enter — новая строка · Esc — отменить"
        field.string = mark.text
        field.onChange = { [weak self] in self?.updateInput(restyle: false) }
        field.onEnd = { [weak self] in self?.endInput(commit: $0) }
        addSubview(field, positioned: .below, relativeTo: inspector)
        updateInput(restyle: true)
        refreshStyle()
        window?.makeFirstResponder(field)
        field.setSelectedRange(NSRange(location: mark.text.utf16.count, length: 0))
        needsDisplay = true
    }

    private func updateInput(restyle: Bool) {
        guard let field = input, let mark = editing, scale > 0 else { return }
        if restyle && !field.hasMarkedText() {
            let attributes = mark.style.attributes(scale: scale)
            field.textStorage?.setAttributes(attributes, range: NSRange(location: 0, length: field.string.utf16.count))
            field.typingAttributes = attributes
            field.insertionPointColor = .systemCyan
            field.layer?.backgroundColor = mark.style.fill.cgColor
            field.layer?.cornerRadius = mark.style.radius * scale
            // Keep the outline inside the line fragment. NSTextView clips
            // glyphs outside the fragment even when the view has an inset.
            field.textContainer?.lineFragmentPadding = mark.style.padding.width * scale
            field.textContainerInset = CGSize(width: 0, height: mark.style.padding.height * scale)
            field.setStyle(mark.style,scale:scale)
        }
        var preview = mark
        preview.text = field.string + (field.string.isEmpty || field.string.hasSuffix("\n") ? " " : "")
        preview.fitLabel(in: crop?.rect ?? area)
        let r = preview.rect
        let width = min(bounds.width, max(72, ceil(r.width * scale) + 6))
        let height = min(bounds.height, ceil(r.height * scale) + 4)
        let x = min(bounds.width - width, offset.x + r.minX * scale)
        let y = max(0, offset.y + r.maxY * scale - height)
        let frame = CGRect(x: x, y: y, width: width, height: height)
        let rotation = mark.rotation*180 / .pi
        if field.unrotatedFrame != frame || field.appliedRotation != rotation {
            field.unrotatedFrame = frame
            field.appliedRotation = rotation
            field.frameCenterRotation = 0
            field.frame = frame
            field.frameCenterRotation = rotation
        }
    }

    private func endInput(commit: Bool = true) {
        guard let field = input, var mark = editing else { return }
        let index = editingIndex
        mark.text = field.string
        mark.color = mark.style.ink
        editing = nil
        editingIndex = nil
        input = nil
        window?.makeFirstResponder(self)
        field.removeFromSuperview()
        if commit && !mark.text.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
            mark.fitLabel(in: crop?.rect ?? area)
            if let index {
                checkpoint()
                marks[index] = mark
                selection = index
            } else if marks.count < MAX_MARKS {
                append(mark)
                selection = marks.indices.last
            } else { NSSound.beep() }
        } else { selection = index }
        refreshStyle()
        needsDisplay = true
    }
}

extension MarkCanvas {
    private func object(at point: CGPoint) -> Int? {
        // Grab an overlapping spotlight by its rim. The clear interior
        // still lets the user select annotations underneath.
        let margin = 5 / scale
        var light: Int?
        for index in marks.indices.reversed() where marks[index].tool == .spotlight {
            let mark = marks[index]
            guard mark.hit(point, margin:margin) else { continue }
            let local = point.applying(mark.transform.inverted())
            if !mark.rect.insetBy(dx:margin, dy:margin).contains(local) { return index }
            if light == nil { light = index }
        }
        if tool == .spotlight, let light, selection == light { return light }
        return marks.lastIndex { !$0.locked && $0.tool.isLayer && $0.hit(point, margin:margin) } ?? light
    }

    private func sampleColor(at p: CGPoint) -> NSColor {
        let x = min(area.width*density-1,floor(p.x*density)), y = min(area.height*density-1,floor(p.y*density))
        let pixel = CGRect(x: x, y: area.height*density-y-1, width: 1, height: 1)
        guard let image = nativeImage.cropping(to: pixel) else { return .black }
        return NSBitmapImageRep(cgImage: image).colorAt(x: 0, y: 0)?.usingColorSpace(.sRGB) ?? .black
    }

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        if let tracking { removeTrackingArea(tracking) }
        let tracking = NSTrackingArea(rect: .zero, options: [.mouseMoved,.mouseEnteredAndExited,.activeInKeyWindow,.inVisibleRect],
                                      owner: self)
        addTrackingArea(tracking)
        self.tracking = tracking
    }

    override func mouseExited(with event: NSEvent) {
        guard !selectingRegion else { return }
        updateHover(nil)
        if drag == nil { NSCursor.arrow.set() }
    }

    override func mouseEntered(with event: NSEvent) {
        if isCapture { mouseMoved(with: event) }
    }

    func updateCapturePointer(at location: CGPoint) {
        guard isCapture, tool.crops, marks.isEmpty, draft == nil, drag == nil else { return }
        updateHover(bounds.contains(location) && barFrame?.contains(location) != true ? location : nil)
    }

    override func mouseMoved(with event: NSEvent) {
        guard drag == nil, draft == nil else { return }
        let location = convert(event.locationInWindow, from: nil)
        guard barFrame?.contains(location) != true,
              inspector.isHidden || !inspector.frame.contains(location), input == nil else {
            updateHover(nil)
            if input == nil { NSCursor.arrow.set() }
            return
        }
        let p = point(event)
        updateHover(isCapture && tool.crops && marks.isEmpty ? location : nil)
        if inspector.samplePending { NSCursor.crosshair.set(); return }
        if let frame = transformFrame, let grip = frame.objectGrip(at:p,scale:scale) {
            setGripCursor(grip, for:frame, at:p)
        } else if let crop, let grip = crop.handle(at:p,tolerance:6/scale) {
            setGripCursor(grip, for:crop, at:p)
        } else if (tool.crops || tool == .select) && (object(at: p) != nil || crop?.path().contains(p) == true) {
            NSCursor.openHand.set()
        } else if tool.caption { NSCursor.iBeam.set() }
        else { (tool == .select ? NSCursor.arrow : NSCursor.crosshair).set() }
    }

    private func setGripCursor(_ grip: Int, for mark: Mark, at point: CGPoint) {
        if grip == Mark.rotateGrip {
            RotationCursor.at(mark.cornerAngle(at:point)).set()
        } else {
            ResizeCursor.at(mark.resizeAngle(grip:grip)).set()
        }
    }

    private func updateHover(_ location: CGPoint?) {
        let next = tool == .regionRectangle ? location.map(imagePoint).flatMap { p in targets.first { $0.contains(p) } } : nil
        if next != hover { hover = next; needsDisplay = true }
        if magnifier && location != pointer {
            for p in [location, pointer].compactMap({ $0 }) {
                setNeedsDisplay(CGRect(origin: p, size: .zero).insetBy(dx: -loupe.redrawRadius, dy: -loupe.redrawRadius))
            }
        }
        pointer = location
    }
}

extension MarkCanvas {
    func changeZoom(_ value: CGFloat, anchor: CGPoint? = nil) {
        guard drag == nil, draft == nil, input == nil else { return }
        let next = min(12,max(1,value)), factor = next/zoom
        let point = anchor ?? CGPoint(x:bounds.midX,y:bounds.midY)
        pan.x = pan.x * factor + (point.x-bounds.midX)*(1-factor)
        pan.y = pan.y * factor + (point.y-bounds.midY)*(1-factor)
        zoom = next
        constrainPan()
    }

    private func constrainPan() {
        let dx = max(0,(area.width*scale-bounds.width)/2)
        let dy = max(0,(area.height*scale-bounds.height)/2)
        pan.x = min(dx,max(-dx,pan.x))
        pan.y = min(dy,max(-dy,pan.y))
        if isCapture && hasCrop { updateBarPosition() }
        if let pointer, !selectingRegion { updateHover(pointer) }
        needsDisplay = true
    }

    override func magnify(with event: NSEvent) {
        changeZoom(zoom*(1+event.magnification), anchor:convert(event.locationInWindow,from:nil))
    }

    override func scrollWheel(with event: NSEvent) {
        if isCapture, magnifier, pointer != nil, input == nil, zoom == 1,
           (tool.crops || selectingRegion), event.modifierFlags.intersection([.command,.option,.control]).isEmpty {
            guard event.momentumPhase.isEmpty else { return }
            if event.phase == .began { wheelDelta = 0 }
            adjustLoupe(by:event.scrollingDeltaY, precise:event.hasPreciseScrollingDeltas)
            return
        }
        guard drag == nil, draft == nil, input == nil else { return }
        if event.modifierFlags.contains(.command) {
            changeZoom(zoom*exp(event.scrollingDeltaY*0.025),anchor:convert(event.locationInWindow,from:nil))
        } else if zoom > 1 {
            let unit: CGFloat = event.hasPreciseScrollingDeltas ? 1 : 16
            pan.x += event.scrollingDeltaX*unit
            pan.y += event.scrollingDeltaY*unit
            constrainPan()
        } else { super.scrollWheel(with:event) }
    }

    func adjustLoupe(by delta: CGFloat, precise: Bool) {
        guard delta != 0 else { return }
        if delta * wheelDelta < 0 { wheelDelta = 0 }
        wheelDelta += delta
        guard !precise || abs(wheelDelta) >= 26 else { return }
        let sizes = CaptureLoupe.sizes
        let next = (sizes.firstIndex(of:Int(loupe.cell)) ?? 1) + (wheelDelta > 0 ? 1 : -1)
        wheelDelta = 0
        guard sizes.indices.contains(next) else { return }
        loupe = CaptureLoupe(size:sizes[next],gridVisible:loupe.gridVisible)
        needsDisplay = true
    }

    func toggleLock(all: Bool) {
        let indices = all ? marks.indices.filter { marks[$0].locked } : selectedIndices.filter { marks[$0].tool.isLayer }
        guard !indices.isEmpty else { return }
        checkpoint()
        for i in indices { marks[i].locked = !all }
        selection = nil
        refreshStyle()
    }

    func align(_ mode: Int) {
        guard (0...7).contains(mode), selectedIndices.count >= (mode >= 6 ? 3 : 2) else { return }
        let horizontal = mode < 3 || mode == 6
        let boxes = selectedIndices.map { ($0,marks[$0].visualBounds) }
        func origin(_ r: CGRect) -> CGFloat { horizontal ? r.minX : r.minY }
        func size(_ r: CGRect) -> CGFloat { horizontal ? r.width : r.height }
        let group = boxes.reduce(CGRect.null) { $0.union($1.1) }
        let gap = sySpacing(size(group),boxes.reduce(0) { $0 + size($1.1) },Int32(boxes.count))
        var position = origin(group)
        checkpoint()
        for (i,r) in boxes.sorted(by: { origin($0.1) < origin($1.1) }) {
            let step = mode >= 6 ? position-origin(r) : syAlignment(origin(r),size(r),origin(group),size(group),Int32(mode%3))
            marks[i].move(by:CGPoint(x:horizontal ? step : 0, y:horizontal ? 0 : step))
            position += size(r)+gap
        }
        groupFrame = nil
    }

    func copyStyle() { if let selection { styleSample = marks[selection].style } }
    func pasteStyle() {
        guard let selection, var style = styleSample else { return }
        style.symbol = marks[selection].style.symbol
        style.cursor = marks[selection].style.cursor
        applyStyle(style)
        refreshStyle()
    }

    private func addEditingCommands(_ menu: NSMenu) {
        menu.addItem(.separator())
        let commands = ["По левому краю","По центру по горизонтали","По правому краю","По нижнему краю",
                        "По центру по вертикали","По верхнему краю","Равные интервалы по горизонтали","Равные интервалы по вертикали",
                        "Копировать стиль    ⌥⌘C","Вставить стиль    ⌥⌘V","Запомнить стиль инструмента","Применить избранный стиль",
                        "Заблокировать    ⌘L","Разблокировать всё    ⇧⌘L","Сохранить проект…    ⌘S"]
        for (i,title) in commands.enumerated() {
            if i < 8 && selectedIndices.count < (i >= 6 ? 3 : 2) { continue }
            if (8...11).contains(i) && selection == nil { continue }
            let parts = title.components(separatedBy:"    ")
            let label = uiString(parts[0]) + (parts.count > 1 ? "    " + parts[1] : "")
            let item = menu.addItem(withTitle:label,action:#selector(editCommand(_:)),keyEquivalent:"")
            item.tag = i
            item.target = self
            if i == 9 { item.isEnabled = styleSample != nil }
            if i == 11 { item.isEnabled = styleStore?.object(forKey:"Favorite."+styleTool.rawValue) != nil }
            if i == 13 { item.isEnabled = marks.contains(where:\.locked) }
        }
    }

    @objc private func editCommand(_ item:NSMenuItem) {
        let key = "Favorite."+styleTool.rawValue
        switch item.tag {
        case 8: copyStyle()
        case 9: pasteStyle()
        case 10: if let selection { styleStore?.set(marks[selection].style.fields,forKey:key) }
        case 11:
            if let values = styleStore?.dictionary(forKey:key) {
                var style = MarkStyle()
                style.load(values,for:styleTool)
                applyStyle(style)
                refreshStyle()
            }
        case 12,13: toggleLock(all:item.tag == 13)
        case 14: saveProject()
        default: align(item.tag)
        }
    }

    @objc func saveProject() {
        endInput()
        guard drag == nil, draft == nil else { return }
        let panel = NSSavePanel()
        panel.nameFieldStringValue = "ShareY.sharey"
        panel.message = "Проект содержит весь исходный снимок, включая области за рамкой и под размытием. Для отправки используйте готовый снимок."
        let level = window?.level
        window?.level = .normal
        defer { if let level { window?.level = level }; restoreFocus() }
        guard panel.runModal() == .OK, let url = panel.url else { return }
        do { try MarkProject.encode(original,marks).write(to:url,options:.atomic) }
        catch { presentError(error) }
    }

    func loadMarks(_ values:[Mark]) {
        marks = values
        selection = nil
        history.removeAll()
        redoHistory.removeAll()
        needsDisplay = true
    }
}
