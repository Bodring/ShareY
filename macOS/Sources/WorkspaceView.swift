import SwiftUI

private struct GlyphOptions: Equatable {
    var style = 0
    var editorStyle = -1
    var custom = ""
    var base = 0
    var revision = 0
}

private enum GlyphKey: EnvironmentKey {
    static let defaultValue = GlyphOptions()
}

private extension EnvironmentValues {
    var glyphOptions: GlyphOptions {
        get { self[GlyphKey.self] }
        set { self[GlyphKey.self] = newValue }
    }
}

// The main window and the floating preview have separate hosting views.
// Observe icon preferences once per view hierarchy, including on pinned shots.
private struct GlyphPreferences: ViewModifier {
    @AppStorage("IconStyle") private var style = 0
    @AppStorage("EditorIconStyle") private var editorStyle = -1
    @AppStorage("CustomIconPack") private var custom = ""
    @AppStorage("CustomIconBase") private var base = 0
    @AppStorage("IconRevision") private var revision = 0

    func body(content: Content) -> some View {
        content.environment(\.glyphOptions, GlyphOptions(style:style,editorStyle:editorStyle,custom:custom,
                                                         base:base,revision:revision))
    }
}

extension View {
    func shareGlyphPreferences() -> some View { modifier(GlyphPreferences()) }
}

struct ShareGlyph: View {
    let name: String
    let size: CGFloat
    private let editor: Bool
    @Environment(\.glyphOptions) private var options
    @Environment(\.displayScale) private var displayScale

    init(_ name: String, _ size: CGFloat = 18, editor: Bool = false) {
        self.name = name
        self.size = size
        self.editor = editor
    }
    var body: some View {
        let selected = editor && options.editorStyle >= 0 ? options.editorStyle : options.style
        // Keep compact tool lists at the capture bar's size, including on Retina.
        let gridSize: CGFloat = editor && (16..<20).contains(size) ? 16 : size
        let pixels = Int((gridSize * displayScale).rounded())
        if let (image,pack) = ShareIcons.glyph(name,style:selected,custom:options.custom,fallback:options.base,pixels:pixels) {
            let side = pack.usesPixelGrid ? gridSize : size
            // Below the native grid a nearest-neighbour reduction drops entire strokes.
            let nearest = pack.usesPixelGrid && pixels >= 16
            Image(nsImage:image).renderingMode(image.isTemplate ? .template : .original)
                .resizable().interpolation(nearest ? .none : .high)
                .scaledToFit().frame(width:side,height:side)
                .frame(width:size,height:size).id(options.revision)
        }
    }
}

private struct ToolRows: Layout {
    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        let proposed = proposal.width ?? .infinity
        let width = proposed.isFinite ? max(0, proposed) : CGFloat(subviews.count * 36)
        let columns = Int(syToolColumns(Int32(min(width,10000)),Int32(subviews.count)))
        let rows = (subviews.count + columns - 1) / columns
        return CGSize(width:width,height:CGFloat(rows * 32 + 8))
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        let columns = Int(syToolColumns(Int32(bounds.width),Int32(subviews.count)))
        let step = min(36, bounds.width / CGFloat(columns))
        for (i, child) in subviews.enumerated() {
            let row = i / columns
            let count = min(columns, subviews.count - row * columns)
            let x = bounds.midX + (CGFloat(i % columns) - CGFloat(count-1)/2) * step
            child.place(at:CGPoint(x:x,y:bounds.minY + CGFloat(row * 32 + 20)),anchor:.center,proposal:.unspecified)
        }
    }
}

struct ToolStrip: View {
    let tools: [Tool]
    var body: some View {
        ToolRows {
            ForEach(tools, id: \.self) { tool in
                ShareGlyph(tool.asset, 19, editor:true).help(tool.hint)
            }
        }
    }
}

private enum RadiusKey: EnvironmentKey {
    static let defaultValue: CGFloat? = nil
}

private enum KeyboardNavigationKey: EnvironmentKey {
    static let defaultValue = false
}

extension EnvironmentValues {
    var shareKeyboardNavigation: Bool {
        get { self[KeyboardNavigationKey.self] }
        set { self[KeyboardNavigationKey.self] = newValue }
    }

    var shareRadius: CGFloat? {
        get { self[RadiusKey.self] }
        set { self[RadiusKey.self] = newValue }
    }
}

// Keep the normal key-view order and activation. Only button chrome changes,
// so text fields, toggles and other controls keep their native focus behavior.
enum WorkspaceButton: PrimitiveButtonStyle {
    case standard, row, plain

    func makeBody(configuration: Configuration) -> some View {
        Group {
            switch self {
            case .standard: Button(configuration).buttonStyle(.automatic)
            case .row: Button(configuration).buttonStyle(HoverRow())
            case .plain: Button(configuration).buttonStyle(.plain)
            }
        }
        .modifier(ButtonFocus())
    }

    private struct ButtonFocus: ViewModifier {
        @FocusState private var focused: Bool
        @Environment(\.shareKeyboardNavigation) private var keyboardNavigation
        @Environment(\.shareRadius) private var radius
        @Environment(\.colorSchemeContrast) private var contrast

        func body(content: Content) -> some View {
            content
                .focused($focused)
                .focusEffectDisabled()
                .overlay {
                    if keyboardNavigation && focused {
                        RoundedRectangle(cornerRadius: radius ?? 8)
                            .fill(.tint.opacity(contrast == .increased ? 0.35 : 0.19))
                            .allowsHitTesting(false)
                            .accessibilityHidden(true)
                    }
                }
        }
    }
}

private struct HoverRow: ButtonStyle {
    @State private var over = false
    @Environment(\.isEnabled) private var enabled
    @Environment(\.shareRadius) private var radius
    func makeBody(configuration: Configuration) -> some View {
        configuration.label.contentShape(Rectangle())
            .background(Color.primary.opacity(configuration.isPressed ? 0.13 : over && enabled ? 0.065 : 0),
                        in: RoundedRectangle(cornerRadius: radius ?? 9))
            .opacity(enabled ? 1 : 0.45)
            .onHover { over = $0 }
    }
}

// Measure before SwiftUI subtracts a non-overlay scroller from the clip
// view. Its track fits in the trailing margin even when it comes and goes.
struct WorkspaceScroll<Content: View>: View {
    var leading: CGFloat = 32
    var trailing: CGFloat = 32
    @ViewBuilder var content: Content

    var body: some View {
        GeometryReader { pane in
            ScrollView {
                content
                    .frame(width: max(0, pane.size.width - leading - trailing), alignment: .leading)
                    .padding(.leading, leading)
                    .frame(maxWidth: .infinity, alignment: .leading)
            }
        }
    }
}

struct WorkspaceView: View {
    @ObservedObject var model: WorkspaceState
    @AppStorage("SystemSidebar") private var systemSidebar = false

    var body: some View {
        GeometryReader { geometry in
            let plan = syWorkspaceLayout(Int32(geometry.size.width), systemSidebar ? 254 : 232,
                                         model.collapsed ? 1 : 0, model.expandNarrow ? 1 : 0)
            WorkspaceContents(plan:plan,systemSidebar:systemSidebar,model:model)
        }
        .frame(minWidth: model.minimumContentSize.width, minHeight: model.minimumContentSize.height)
        .ignoresSafeArea()
    }
}

// Only discrete layout choices cross this boundary. Resizing within one
// mode lets SwiftUI place existing views without reconstructing the page.
private struct WorkspaceContents: View {
    let plan: SYWorkspaceLayout
    let systemSidebar: Bool
    @ObservedObject var model: WorkspaceState
    @Environment(\.colorScheme) private var scheme

    @State private var previewTheme:Int?
    @AppStorage("SidebarSections") private var sections = ""
    @AppStorage("CompactWindow") private var compactWindow = false
    @AppStorage("UnifiedHeader") private var unifiedHeader = false
    @AppStorage("SidebarIconSize") private var iconSize = 18
    private var railIcon: CGFloat { CGFloat(min(24,max(14,iconSize))) }
    @State private var query = ""
    @FocusState private var searching: Bool
    @AppStorage("ToolOrder") private var order = ""
    private var prefs: Preferences {
        var value = model.preferences
        if model.page == .appearance, let previewTheme { value.chooseTheme(previewTheme,light:scheme == .light) }
        return value
    }
    private var dense:Bool { compactWindow || prefs[COMPACT] == 1 }
    private func uiFont(_ size:CGFloat,weight:Font.Weight = .regular) -> Font {
        if prefs[FACE_OPT] != 0,let face = Preferences.faces[prefs[FACE_OPT]],NSFont(name:face,size:size) != nil {
            return Font.custom(face,size:size).weight(weight)
        }
        return .system(size:size,weight:weight)
    }
    private var accent: Color { Color(nsColor: prefs.palette(2, light: scheme == .light)) }
    private var foreground: Color { Color(nsColor: prefs.palette(1, light: scheme == .light)) }
    private var background: Color { Color(nsColor: prefs.palette(0, light: scheme == .light)) }
    private var rail: Color { Color.black.opacity(scheme == .dark ? 0.105 : 0.035) }
    private var version: String { Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "0.8.1" }

    var body: some View {
        VStack(spacing: 0) {
            header(plan)
            Divider().opacity(unifiedHeader ? 0 : 1)
            HStack(spacing: 0) {
                navigation(compact: compactWindow || plan.compact != 0).frame(width: compactWindow ? 78 : CGFloat(plan.sidebar))
                if !systemSidebar { Divider() }
                page(plan)
                    .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
            }
        }
        .buttonStyle(WorkspaceButton.standard)
        .font(uiFont(dense ? 13 : 14))
        .foregroundStyle(foreground)
        .tint(accent)
        .background(background)
        .environment(\.shareKeyboardNavigation, model.keyboardNavigation)
        .environment(\.shareRadius, prefs[RADIUS] < 0 ? nil : prefs.corner(10))
        .shareGlyphPreferences()
    }

    private func header(_ plan: SYWorkspaceLayout) -> some View {
        HStack(spacing: 7) {
            Button {
                if compactWindow { compactWindow = false; model.collapsed = false }
                else if plan.autoCompact != 0 { model.expandNarrow.toggle() }
                else { model.collapsed.toggle() }
            } label: { ShareGlyph("toggle-sidebar", 17).frame(width: 30, height: 30) }
                .help("Боковая панель")
            Button { model.navigate(backwards: true) } label: { ShareGlyph("back", 17).frame(width: 26, height: 30) }
                .disabled(model.back.isEmpty).help("Назад")
            Button { model.navigate(backwards: false) } label: { ShareGlyph("forward", 17).frame(width: 26, height: 30) }
                .disabled(model.forward.isEmpty).help("Вперёд")
            Divider().frame(height: 19).padding(.horizontal, 5)
            ShareGlyph("logo", 23)
            Text("ShareY").font(.system(size: 16, weight: .medium))
            if plan.autoCompact == 0 { Text("v" + version).foregroundStyle(.secondary).font(.system(size: 12)) }
            Spacer()
            Circle().fill(model.recording != nil ? .red : !model.hasAccess || !model.conflicts.isEmpty ? .orange : .green)
                .frame(width: 7, height: 7)
            Text(uiString(model.status)).font(.system(size: 12)).foregroundStyle(.secondary).lineLimit(1).help(uiString(model.status))
            if let key = model.recording {
                Button("Остановить") { run(key) }.disabled(!model.enabled(key)).foregroundStyle(.red)
            } else if !model.hasAccess {
                Button(uiString(model.requested ? "Настройки macOS…" : "Дать доступ…")) { model.window?.requestAccess?() }
                    .disabled(model.busy).foregroundStyle(accent)
            } else if !model.conflicts.isEmpty {
                Button("Повторить") { model.window?.retryKeys?() }.foregroundStyle(accent)
            }
        }
        .buttonStyle(WorkspaceButton.row)
        .padding(.leading, model.headerLeading).padding(.trailing, 20)
        .frame(height: model.headerHeight).background(unifiedHeader ? Color.clear : rail)
    }

    private func run(_ key: Hotkey) { model.window?.performCommand?(key) }

    private func sidebarItem(_ id: SectionID, compact: Bool) -> some View {
        let active = model.page == id || (id == .region && model.page == .toolbar)
        return Button { model.go(id) } label: {
            HStack(spacing: 12) {
                ShareGlyph(id.icon,railIcon).frame(width:max(20,railIcon))
                if !compact {
                    Text(id.title).lineLimit(1).minimumScaleFactor(0.9)
                    Spacer(minLength: 0)
                    if id == .search { Text("⌘F").font(.caption).foregroundStyle(.secondary) }
                    if id == .capture || id == .record { ShareGlyph("submenu", 13).opacity(0.7) }
                }
            }
            .padding(.horizontal, compact ? 2 : 12)
            .frame(maxWidth: .infinity, minHeight: dense ? 30 : 36)
            .foregroundStyle(active ? accent : foreground)
            .background(active ? accent.opacity(0.15) : .clear, in: RoundedRectangle(cornerRadius: prefs.corner(10)))
            .overlay(alignment: .leading) {
                if active { Capsule().fill(accent).frame(width: 3, height: 22).offset(x: -5) }
            }
        }.help(id.title).accessibilityLabel(id.title)
    }

    @ViewBuilder private func navigation(compact: Bool) -> some View {
        if systemSidebar {
            #if compiler(>=6.2)
            if #available(macOS 26.0, *) {
                sidebar(compact:compact).glassEffect(.regular, in: .rect(cornerRadius: 20)).padding(7)
            } else {
                sidebar(compact:compact).background(.regularMaterial, in: RoundedRectangle(cornerRadius: 16)).padding(7)
            }
            #else
            sidebar(compact:compact).background(.regularMaterial, in: RoundedRectangle(cornerRadius: 16)).padding(7)
            #endif
        } else {
            sidebar(compact:compact).background(rail)
        }
    }

    private func sidebar(compact: Bool) -> some View {
        VStack(spacing: 3) {
            WorkspaceScroll(leading: compact ? 18 : 10, trailing: 18) {
                VStack(spacing: 2) {
                    if prefs[HISTORY_ON] == 1 { sidebarItem(.gallery, compact:compact) }
                    sidebarItem(.capture, compact:compact)
                    sidebarItem(.record, compact:compact)
                    Button { run(.picker) } label: {
                        HStack(spacing: 12) {
                            ShareGlyph("eyedropper",railIcon).frame(width:max(20,railIcon))
                            if !compact {
                                Text("Пипетка")
                                Spacer()
                                shortcut(.picker)
                            }
                        }.padding(.horizontal, compact ? 2 : 12).frame(maxWidth: .infinity, minHeight: dense ? 30 : 36)
                    }.disabled(!model.enabled(.picker)).help("Пипетка")
                    Divider().padding(10)
                    if !compact {
                        Text("НАСТРОЙКИ").font(.system(size: 11, weight: .medium)).tracking(1)
                            .foregroundStyle(.secondary).frame(maxWidth: .infinity, alignment: .leading)
                            .padding(.leading, 13).padding(.bottom, 8)
                    }
                    ForEach(SidebarLayout(sections).visible, id: \.self) {
                        sidebarItem($0, compact:compact)
                    }
                }.padding(.vertical, 13)
            }
            Divider().padding(.horizontal, 18)
            Button { model.window?.showFolder?() } label: {
                HStack(spacing: 12) {
                    ShareGlyph("open-folder",railIcon).frame(width:max(20,railIcon))
                    if !compact { Text("Папка снимков"); Spacer() }
                }.padding(.horizontal, 12).frame(maxWidth: .infinity, minHeight: 38)
            }.help("Папка снимков").padding(9)
        }.buttonStyle(WorkspaceButton.row)
    }

    private func shortcut(_ key: Hotkey) -> some View {
        let conflict = model.conflicts.contains(key)
        // Use explicit sRGB values so the system accent or button tint cannot
        // turn the warning into a low-contrast label inside a material sidebar.
        let warning = scheme == .dark
            ? Color(.sRGB, red: 1, green: 0.76, blue: 0.38)
            : Color(.sRGB, red: 0.55, green: 0.24, blue: 0.02)
        return Text(prefs[KEYS] == 0 ? "" : conflict ? uiString("Занято") : key.label)
            .font(.system(size: 13, weight: .medium)).foregroundStyle(conflict ? warning : foreground.opacity(0.62))
    }

    private func page(_ plan: SYWorkspaceLayout) -> some View {
        let inset = CGFloat(plan.inset)
        let form = ![SectionID.capture,.record,.search,.gallery,.about].contains(model.page)
        return VStack(alignment: .leading, spacing: 0) {
            HStack(spacing: 10) {
                if ![.capture, .record, .gallery].contains(model.page) {
                    Button("Настройки") { model.go(.general) }.buttonStyle(WorkspaceButton.plain).foregroundStyle(.secondary)
                    ShareGlyph("submenu", 12)
                    if model.page == .toolbar && plan.compactTitle == 0 {
                        Button("Захват области") { model.go(.region) }.buttonStyle(WorkspaceButton.plain)
                        ShareGlyph("submenu", 12)
                    }
                }
                Text(model.page.title).fontWeight(.semibold).foregroundStyle(accent)
                Spacer()
                if model.page == .capture || model.page == .record {
                    Button { model.go(model.page == .capture ? .region : .video) } label: {
                        HStack { ShareGlyph("settings", 16); Text("Параметры") }
                            .font(.system(size: 13)).padding(7)
                    }.buttonStyle(WorkspaceButton.row)
                }
            }.font(.system(size: 18))
                .frame(maxWidth: form ? 704 : .infinity)
                .padding(.horizontal, inset).frame(maxWidth:.infinity)
                .padding(.top, 24).padding(.bottom, 12)
            switch model.page {
            case .gallery:
                Gallery(pin:{ model.window?.pin?($0) },stackFilters:plan.stackFilters != 0, stackActions:plan.stackActions != 0, edit: { model.window?.edit?($0) }, recognize: { model.window?.recognize?($0) })
                    .padding(.horizontal, inset - 16)
            case .capture, .record, .search, .about:
                WorkspaceScroll(leading:inset,trailing:inset) {
                    VStack(alignment: .leading, spacing: 19) {
                        switch model.page {
                        case .capture: capture(stack:plan.stackCards != 0)
                        case .record: recording
                        case .search: search
                        default: about
                        }
                    }.padding(.vertical, 8).padding(.bottom, 18)
                }.id(model.page)
            default:
                SettingsView(previewTheme:$previewTheme, inset:inset, page:model.page,
                             changed:{ model.changed() }, navigate:{ model.go($0) },
                             showPreviewExample:{ model.window?.showPreviewExample?() })
                    .id(model.page)
            }
        }
    }

    private func action(_ name: String, _ icon: String, _ detail: String, key: Hotkey? = nil,
                        primary: Bool = false, perform: @escaping () -> Void) -> some View {
        Button(action: perform) {
            HStack(spacing: 16) {
                ShareGlyph(icon, primary ? 25 : 20)
                    .frame(width: 42, height: 42)
                    .foregroundStyle(primary ? accent : foreground)
                    .background((primary ? accent : foreground).opacity(primary ? 0.14 : 0.055),
                                in: RoundedRectangle(cornerRadius: prefs.corner(10)))
                VStack(alignment: .leading, spacing: 4) {
                    Text(uiString(name)).font(uiFont(dense ? 14 : 15,weight:.semibold))
                    Text(uiString(detail)).font(.system(size: 12)).foregroundStyle(.secondary).lineLimit(2)
                }
                Spacer()
                if let key { shortcut(key) }
                ShareGlyph("submenu", 14).opacity(0.65)
            }.padding(.horizontal, 15).padding(.vertical, dense ? 6 : 12)
        }.buttonStyle(WorkspaceButton.row)
            .disabled(key.map { !model.enabled($0) } ?? (model.busy || model.recording != nil))
    }

    private func capture(stack: Bool) -> some View {
        let actions = stack ? AnyLayout(VStackLayout(spacing: 12)) : AnyLayout(HStackLayout(spacing: 12))
        return Group {
            VStack(spacing: 0) {
                action("Снимок области", "region", prefs[QUICK] == 0 ? "Выделите область, добавьте разметку и нажмите Enter" :
                        "Быстрый снимок · Удерживайте пробел для разметки", key: .region, primary: true) { run(.region) }
                Divider().padding(.leading, 73)
                action("Активное окно", "capture-window", "Последнее активное окно другого приложения", key: .window) { run(.window) }
                Divider().padding(.leading, 73)
                action("Весь монитор", "capture-monitor", "Экран под указателем", key: .display) { run(.display) }
            }.background(foreground.opacity(0.045), in: RoundedRectangle(cornerRadius: prefs.corner(12)))
            HStack {
                Text("Панель редактора").fontWeight(.semibold)
                Spacer()
                Button("Настроить панель") { model.go(.toolbar) }.buttonStyle(WorkspaceButton.plain).foregroundStyle(accent)
            }
            Button { model.go(.toolbar) } label: {
                ToolStrip(tools: ToolbarOrder(order).visible)
                    .padding(7).background(rail, in: RoundedRectangle(cornerRadius: prefs.corner(10,toolbar:true)))
                    .overlay(RoundedRectangle(cornerRadius: prefs.corner(10,toolbar:true)).stroke(foreground.opacity(0.12)))
            }.buttonStyle(WorkspaceButton.row)
            actions {
                action("Разметка области", "tool-arrow", "Открыть панель и рамку") { model.window?.forceEdit?() }
                    .background(foreground.opacity(0.045), in: RoundedRectangle(cornerRadius: prefs.corner(10)))
                action("Рендеринг PDF", "format", "Страница или фрагмент") { model.window?.pdf?() }
                    .background(foreground.opacity(0.045), in: RoundedRectangle(cornerRadius: prefs.corner(10)))
            }
            HStack {
                Button(uiString("Повторить область") + "  " + Hotkey.repeatRegion.label) { run(.repeatRegion) }
                Menu("Ещё") {
                    Button("Скопировать текст области") { model.window?.captureText?() }
                        .disabled(!model.enabled(.region))
                    Button("Область активного окна 1:1…") { model.window?.captureWindowRegion?() }
                        .disabled(!model.enabled(.region))
                    if model.retinaAvailable {
                        Button("Область окна · HiDPI…") { model.window?.captureRetinaRegion?() }
                            .disabled(!model.enabled(.region))
                    }
                    ForEach(NSScreen.screens.indices,id:\.self) { i in
                        if let screen = NSScreen.screens.dropFirst(i).first {
                            Menu("\(i+1). \(screen.localizedName)") {
                                Button("Весь монитор") { model.window?.captureDisplay?(screen,false) }
                                Button("Снимок области…") { model.window?.captureDisplay?(screen,true) }
                            }
                        }
                    }
                    Divider()
                    Button("Несколько областей…") { model.window?.collect?(false) }
                    Button("Снимок с прокруткой…") { model.window?.collect?(true) }
                    Button("Открыть проект…") { model.window?.openProject?() }
                }.fixedSize()
            }.disabled(!model.enabled(.repeatRegion))
            if prefs[HISTORY_ON] == 1 {
                HStack {
                    Text("Недавние файлы").fontWeight(.semibold)
                    Spacer()
                    Button("Галерея") { model.go(.gallery) }.buttonStyle(WorkspaceButton.plain).foregroundStyle(accent)
                }
                if model.files.isEmpty {
                    Text("Здесь появятся сохранённые снимки и записи.").foregroundStyle(.secondary)
                } else {
                    ForEach(model.files.prefix(5), id: \.self) { file in
                        Button { model.window?.showRecent?(file) } label: {
                            HStack {
                                ShareGlyph("recent", 16)
                                Text(file.lastPathComponent).lineLimit(1).truncationMode(.middle)
                                Spacer()
                                ShareGlyph("open", 15)
                            }.padding(.horizontal, 8).frame(height: 30)
                        }.buttonStyle(WorkspaceButton.row).contextMenu {
                            Button("Показать в Finder") { NSWorkspace.shared.activateFileViewerSelecting([file]) }
                            if ["png", "jpeg", "jpg"].contains(file.pathExtension.lowercased()) {
                                Button("Разметить копию") { model.window?.edit?(file) }
                                Button("Скопировать текст") { model.window?.recognize?(file) }
                            }
                        }
                    }
                    Button(uiString("Скопировать текст последнего снимка") + "   " + Hotkey.ocr.label) { run(.ocr) }
                        .disabled(!model.enabled(.ocr))
                }
            }
        }
    }

    private var recording: some View {
        Group {
            if let active = model.recording {
                action("Остановить запись", "record-stop", "Сохранить файл", key: active) { run(active) }
                Button("Отменить запись", role: .destructive) { model.window?.discard?() }
                    .disabled(!model.enabled(active))
            } else {
                ForEach([Hotkey.recording, .gif], id: \.self) { key in
                    let gif = key == .gif
                    let format = gif ? "GIF" : "MP4"
                    VStack(spacing: 0) {
                        action(uiString("Область в") + " " + format, gif ? "record-gif" : "record", "Повторите сочетание для остановки", key: key) { run(key) }
                        Divider().padding(.leading, 73)
                        action(uiString("Монитор в") + " " + format, "capture-monitor", "Весь экран под указателем") { model.window?.fullRecording?(gif) }
                    }.background(foreground.opacity(0.045), in: RoundedRectangle(cornerRadius: prefs.corner(12)))
                }
                Text("Звук и качество MP4 настраиваются в «Видео и GIF». Пауза доступна в меню ShareY.").foregroundStyle(.secondary)
            }
        }
    }

    private var search: some View {
        Group {
            TextField("Поиск по настройкам и инструментам", text: $query)
                .textFieldStyle(.roundedBorder).controlSize(.large).focused($searching).onAppear { searching = true }
            let hits = SectionID.allCases.filter { id in
                id != .search && (id != .gallery || prefs[HISTORY_ON] == 1) &&
                (query.isEmpty || (id.title + " " + id.rawValue + " " + id.keywords).localizedCaseInsensitiveContains(query))
            }
            if hits.isEmpty { Text("Ничего не найдено").foregroundStyle(.secondary) }
            ForEach(hits, id: \.self) { hit in
                Button { model.go(hit) } label: {
                    HStack { ShareGlyph(hit.icon); Text(hit.title); Spacer(); ShareGlyph("submenu", 14) }.padding(6)
                }.buttonStyle(WorkspaceButton.row)
            }
        }
    }

    private var about: some View {
        let build = Bundle.main.object(forInfoDictionaryKey: "CFBundleVersion") as? String
        return VStack(alignment: .leading, spacing: 18) {
            ShareGlyph("logo", 62)
            Text("ShareY   " + version + (build.map { " (\($0))" } ?? "")).font(.title.bold()).textSelection(.enabled)
            Text("Снимки экрана, разметка и запись видео для macOS 15 и новее.")
            Link("Исходный код ShareY", destination: URL(string: "https://github.com/Bodring/ShareY")!)
            Text("GPL-3.0   ·   Значки ShareY, Fugue и Lucide").foregroundStyle(.secondary)
        }
    }
}
