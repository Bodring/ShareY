import SwiftUI
import UniformTypeIdentifiers

struct PreviewSettings: View {
    let changed: () -> Void
    let showExample: () -> Void
    @AppStorage("ShowPreview") private var show = false
    @AppStorage("CompactPreview") private var compact = true
    @AppStorage("PreviewCorner") private var corner = 0
    @AppStorage("PreviewWidth") private var width = 300
    @AppStorage("PreviewSeconds") private var seconds = 5
    @AppStorage("PreviewDoubleClick") private var doubleClick = 0

    var body: some View {
        Section("Миниатюра снимка") {
            Toggle("Показывать миниатюру снимка",isOn:$show)
                .onChange(of: show) { changed() }
            if show {
                Button("Показать пример миниатюры", action: showExample)
                Toggle("Показывать действия только при наведении", isOn: $compact)
                Picker("Двойной щелчок",selection:$doubleClick) {
                    Text("Разметка").tag(0)
                    Text("Скопировать").tag(1)
                    Text("Сохранить как…").tag(2)
                    Text("Скопировать текст").tag(3)
                    Text("Закрепить поверх окон").tag(4)
                }
                Picker("Расположение",selection:$corner) {
                    Text("Справа внизу").tag(0)
                    Text("Слева внизу").tag(1)
                    Text("Справа вверху").tag(2)
                    Text("Слева вверху").tag(3)
                }
                Stepper("\(uiString("Ширина")) — \(width) \(uiString("пт"))",value:$width,in:280...480,step:20)
                Stepper("\(uiString("Скрывать через")) \(seconds) \(uiString("с"))",value:$seconds,in:2...30)
                Text("Нажмите на снимок, чтобы открыть разметку. При наведении таймер останавливается.")
                    .foregroundStyle(.secondary)
                Text("Перетащите изображение в другое приложение или закрепите поверх окон.").foregroundStyle(.secondary)
            }
        }
    }
}

@MainActor
final class PreviewAttachment: ObservableObject {
    @Published var file: URL?
    private(set) var png: Data?
    func remember(_ data: Data?) {
        guard let data, data.count <= 4 * 1024 * 1024 else { return }
        png = data
    }
}

@MainActor
final class ShotPreview: NSPanel {
    enum Action { case copy, save, edit, text, trash, pin, close }
    var onDismiss:(()->Void)?
    var canPerform: () -> Bool = { true }
    private var timer:Task<Void,Never>?
    private var pinned = false
    private var over = false
    private var seconds = 5
    private var remaining: Duration = .zero
    private var deadline: ContinuousClock.Instant?

    static func example() -> CGImage? {
        // Generate the example locally without reading the screen, gallery or clipboard.
        let artwork = HStack(spacing: 14) {
            Image(systemName: "viewfinder").font(.system(size: 48, weight: .medium))
            Text("ShareY").font(.system(size: 44, weight: .bold, design: .rounded))
        }
        .foregroundStyle(.white)
        .frame(width: 480, height: 270)
        .background(LinearGradient(colors: [.indigo, .blue, .teal], startPoint: .topLeading, endPoint: .bottomTrailing))
        let renderer = ImageRenderer(content: artwork)
        renderer.scale = 2
        return renderer.cgImage
    }

    static func placement(in screen: CGRect, ratio: CGFloat, width: Int, corner: Int, compact: Bool,
                          avoiding occupied: [CGRect] = []) -> CGRect {
        let w = min(max(280, CGFloat(width)), 480, max(1, screen.width - 32))
        let imageWidth = w - (compact ? 12 : 20)
        let h = min(max(1, screen.height - 32), min(280, max(90, imageWidth * ratio)) + (compact ? 12 : 56))
        let slot = (0...3).contains(corner) ? corner : 0
        let safe = screen.insetBy(dx: 16, dy: 16)
        let home = CGRect(x: slot % 2 == 0 ? safe.maxX - w : safe.minX,
                          y: slot < 2 ? safe.minY : safe.maxY - h, width: w, height: h)
        let blockers = occupied.filter { $0.intersects(screen) }.map { $0.insetBy(dx: -10, dy: -10) }
        guard blockers.contains(where: home.intersects) else { return home }

        // Try the edges of the visible display and each pinned window. Keep
        // manually positioned pins in place, including on other displays.
        let xs = [safe.minX, safe.maxX - w] + blockers.flatMap { [$0.minX - w, $0.maxX] }
        let ys = [safe.minY, safe.maxY - h] + blockers.flatMap { [$0.minY - h, $0.maxY] }
        var best = home, leastOverlap = CGFloat.infinity, closest = CGFloat.infinity
        for x in xs {
            for y in ys {
                let candidate = CGRect(x: x, y: y, width: w, height: h)
                guard safe.contains(candidate) else { continue }
                let overlap = blockers.reduce(CGFloat.zero) { area, other in
                    let common = candidate.intersection(other)
                    return area + (common.isNull ? 0 : common.width * common.height)
                }
                let distance = hypot(x - home.minX, y - home.minY)
                if overlap < leastOverlap || (overlap == leastOverlap && distance < closest) {
                    best = candidate
                    leastOverlap = overlap
                    closest = distance
                }
            }
        }
        return best
    }

    init(image:CGImage, file:URL?, pinned:Bool = false, screen:NSScreen? = nil,
         avoiding occupied: [CGRect] = [], defaults: UserDefaults = .standard,
         attachment: PreviewAttachment = PreviewAttachment(), action:@escaping (Action)->Void) {
        let compact = defaults.object(forKey:"CompactPreview") as? Bool ?? true
        let target = screen ?? ScreenCapture.display(under:NSEvent.mouseLocation) ?? NSScreen.main
        let rect = Self.placement(in: target?.visibleFrame ?? .zero, ratio: CGFloat(image.height)/CGFloat(image.width),
                                  width: defaults.object(forKey:"PreviewWidth") as? Int ?? 300,
                                  corner: defaults.integer(forKey:"PreviewCorner"), compact: compact, avoiding: occupied)
        super.init(contentRect:rect,styleMask:[.borderless,.nonactivatingPanel,.resizable],backing:.buffered,defer:false)
        self.pinned = pinned
        seconds = min(30,max(2,defaults.object(forKey:"PreviewSeconds") as? Int ?? 5))
        minSize = CGSize(width:280,height:compact ? 102 : 126)
        level = .floating
        isMovableByWindowBackground = true
        isReleasedWhenClosed = false
        isOpaque = false
        backgroundColor = .clear
        hasShadow = true
        hidesOnDeactivate = false
        collectionBehavior = [.canJoinAllSpaces,.fullScreenAuxiliary]
        attachment.file = file
        contentView = NSHostingView(rootView:ShotCard(image:image,attachment:attachment,compact:compact,pinned:pinned,
            hover:{ [weak self] value in self?.setHover(value) },
            perform:{ [weak self] command in
                guard let self else { return }
                if command == .pin {
                    self.pinned.toggle()
                    self.remaining = .seconds(self.seconds)
                    self.schedule()
                    return
                }
                guard command == .close || self.canPerform() else { NSSound.beep(); return }
                self.close()
                action(command)
            }).defaultAppStorage(defaults))
    }

    func present() {
        remaining = .seconds(seconds)
        alphaValue = 0
        orderFrontRegardless()
        schedule()
    }

    func setHover(_ value: Bool) {
        guard over != value else { return }
        if value, let deadline {
            remaining = max(.milliseconds(250), ContinuousClock.now.duration(to: deadline))
        }
        over = value
        schedule()
    }

    private func fade(to value: CGFloat) {
        if NSWorkspace.shared.accessibilityDisplayShouldReduceMotion { alphaValue = value; return }
        NSAnimationContext.runAnimationGroup { context in
            context.duration = 0.16
            animator().alphaValue = value
        }
    }

    private func schedule() {
        timer?.cancel()
        deadline = nil
        guard contentView != nil else { return }
        if alphaValue < 1 { fade(to: 1) }
        guard !pinned, !over else { return }
        let end = ContinuousClock.now + remaining
        deadline = end
        timer = Task { [weak self] in
            do { try await Task.sleep(until:end, clock:.continuous) } catch { return }
            self?.fade(to: 0)
            do { try await Task.sleep(for:.milliseconds(160)) } catch { return }
            self?.close()
        }
    }

    func dismissTransient() { if !pinned { close() } }
    override func close() {
        timer?.cancel()
        timer = nil
        contentView = nil
        super.close()
        onDismiss?()
        onDismiss = nil
    }
}

private struct ShotCard: View {
    let image:CGImage
    @ObservedObject var attachment: PreviewAttachment
    @AppStorage("PreviewDoubleClick") private var doubleClick = 0
    let compact:Bool
    @State var pinned:Bool
    @State private var hovering = false
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.accessibilityVoiceOverEnabled) private var voiceOver
    let hover:(Bool)->Void
    let perform:(ShotPreview.Action)->Void

    private func icon(_ name:String,_ title:String,_ action:ShotPreview.Action) -> some View {
        Button {
            if action == .pin { pinned.toggle() }
            perform(action)
        } label: { ShareGlyph(name,16).frame(width:23,height:24) }
            .help(uiString(title)).accessibilityLabel(uiString(title))
    }

    @ViewBuilder private var clickable: some View {
        let picture = Image(decorative:image,scale:1).resizable().scaledToFit().frame(maxWidth:.infinity,maxHeight:.infinity)
            .contentShape(Rectangle())
        let actions: [ShotPreview.Action] = [.edit,.copy,.save,.text,.pin]
        if doubleClick > 0 && doubleClick < actions.count {
            let command = actions[doubleClick]
            picture.gesture(TapGesture(count:2).exclusively(before:TapGesture()).onEnded { value in
                switch value {
                case .first:
                    if command == .pin { pinned.toggle() }
                    perform(command)
                case .second: perform(.edit)
                }
            })
        } else { picture.onTapGesture { perform(.edit) } }
    }

    private var thumbnail: some View {
        clickable
            .accessibilityLabel(uiString("Разметка"))
            .accessibilityAddTraits(.isButton)
            .accessibilityAction { perform(.edit) }
            .onDrag {
                let provider = NSItemProvider()
                provider.suggestedName = "ShareY.png"
                let cg = image
                let cached = attachment.png
                provider.registerDataRepresentation(forTypeIdentifier:UTType.png.identifier,visibility:.all) { reply in
                    do { reply(try cached ?? CaptureFiles.encodePNG(cg),nil) } catch { reply(nil,error) }
                    return nil
                }
                return provider
            }
    }

    private var actions: some View {
        HStack(spacing:8) {
            icon("copy","Скопировать",.copy)
            icon("save","Сохранить как…",.save)
            icon("tool-freehand","Разметка",.edit)
            icon("copy-text","Скопировать текст",.text)
            icon(pinned ? "pin-filled" : "pin",pinned ? "Открепить" : "Закрепить поверх окон",.pin)
            if attachment.file != nil { icon("delete","Переместить файл в Корзину…",.trash) }
            Spacer(minLength:0)
            icon("close","Закрыть",.close)
        }.buttonStyle(.borderless).shareGlyphPreferences()
    }

    var body: some View {
        Group {
            if compact {
                thumbnail.clipShape(RoundedRectangle(cornerRadius: 9))
                    .overlay(alignment: .bottom) {
                        if hovering || voiceOver {
                            actions.padding(.horizontal, 7).padding(.vertical, 4)
                                .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 9))
                                .padding(4).transition(.opacity)
                        }
                    }
                    .padding(6)
            } else {
                VStack(spacing: 6) {
                    thumbnail
                    actions
                }.padding(10)
            }
        }
        .background(.regularMaterial,in:RoundedRectangle(cornerRadius:15))
        .overlay(RoundedRectangle(cornerRadius:15).strokeBorder(.white.opacity(0.32)).allowsHitTesting(false))
        .onHover { value in
            withAnimation(reduceMotion ? nil : .easeOut(duration: 0.14)) { hovering = value }
            hover(value)
        }
    }
}
