import SwiftUI

@MainActor
final class CaptureTimings: ObservableObject {
    static let shared = CaptureTimings()
    @Published var frame: Duration?
    @Published var publish: Duration?
    @Published var ready: Duration?
    @Published var save: Duration?
}

private struct CaptureDiagnostics: View {
    @ObservedObject var times = CaptureTimings.shared
    private func row(_ title:String, _ duration:Duration?) -> some View {
        LabeledContent(uiString(title)) {
            if let duration {
                let parts = duration.components
                let ms = Double(parts.seconds)*1000 + Double(parts.attoseconds)/1e15
                Text(Measurement(value:ms,unit:UnitDuration.milliseconds),
                     format:.measurement(width:.abbreviated,usage:.asProvided,numberFormatStyle:.number.precision(.fractionLength(2))))
                    .monospacedDigit()
            } else { Text("—") }
        }
    }
    var body: some View {
        DisclosureGroup("Последние замеры") {
            row("Получение кадра",times.frame)
            row("Публикация в буфере",times.publish)
            row("Готовность PNG",times.ready)
            row("Запись файла",times.save)
        }
    }
}
import UniformTypeIdentifiers

extension Preferences {
    static var themes: [Int] {
        (0..<Int(syThemeCount())).map { Int(syThemeFamily(Int32($0))) }.filter { $0 >= 0 }
    }

    func palette(_ role: UInt32, light: Bool) -> NSColor {
        let family = colorValue(THEME,light:light)
        let variant = UInt32(themeVariant(Int32(family), light ? 1 : 0))
        let override = colorValue(role == 0 ? PAPER : role == 1 ? INK : ACCENT,light:light)
        let rgb = override < 16777216 ? UInt32(override) : syThemeColor(variant, light ? 1 : 0, role)
        return NSColor(srgbRed: CGFloat(rgb & 255) / 255, green: CGFloat((rgb >> 8) & 255) / 255,
                       blue: CGFloat(rgb >> 16) / 255, alpha: 1)
    }

    @MainActor
    func apply(to window: NSWindow) {
        window.appearance = [nil, NSAppearance(named: .aqua), NSAppearance(named: .darkAqua)][self[MODE]]
        window.backgroundColor = NSColor(name: nil) { appearance in
            palette(0, light: appearance.bestMatch(from: [.aqua, .darkAqua]) == .aqua)
        }
    }
}

struct SettingsView: View {
    @State private var preferences = Preferences()
    @AppStorage("SmartGuides") private var smartGuides = false
    @AppStorage("ShowQuickActions") private var showQuickActions = false
    @AppStorage("LoupeSize") private var loupeSize = 8
    @AppStorage("LoupeGrid") private var loupeGrid = true
    @AppStorage("SelectionDimming") private var dimming = 52
    @AppStorage("AvoidSelection") private var avoidSelection = true
    @AppStorage("FastClipboardPNG") private var fastPNG = false
    @AppStorage("ShowPreview") private var showPreview = false
    @AppStorage("CaptureDelay") private var delay = 0
    @AppStorage("ExcludeNotifications") private var excludeNotifications = false
    @AppStorage("CaptureHDR") private var hdr = false
    @AppStorage("ExpireDays") private var expireDays = 0
    @State private var profile = 0
    @State private var folder = CaptureFiles.directory
    @State private var error: String?
    @AppStorage("MP4Preset") private var video = 1
    @AppStorage("GIFPreset") private var gif = 1
    @AppStorage("ColorFormat") private var colorFormat = 0
    @State private var browser = "Mozilla"
    @State private var connection = ""
    @AppStorage("EditorIconStyle") private var editorIcons = -1
    @AppStorage("IconStyle") private var icons = 0
    @AppStorage("UnifiedHeader") private var unifiedHeader = false
    @AppStorage("SystemSidebar") private var systemSidebar = false
    @AppStorage("StartInMenuBar") private var quiet = false
    @AppStorage("ToolOrder") private var order = ""
    @Environment(\.colorScheme) private var scheme
    @Binding var previewTheme:Int?
    let inset: CGFloat
    let page: SectionID
    let changed: () -> Void
    let navigate: (SectionID) -> Void
    let showPreviewExample: () -> Void

    private func save() {
        preferences.save()
        changed()
    }

    private func toggle(_ label: String, _ id: Int) -> some View {
        Toggle(uiString(label), isOn: Binding(get: { preferences[id] == 1 }, set: { value in
            preferences[id] = value ? 1 : 0
            if preferences[SAVE] == 0 && preferences[COPY] == 0 {
                preferences[id == SAVE ? COPY : SAVE] = 1
            }
            save()
        }))
    }

    private func value(_ id: Int) -> Binding<Int> {
        Binding(get: { preferences[id] }, set: { preferences[id] = $0; save() })
    }

    private func fileField(_ id: Int) -> Binding<Int> {
        Binding(get: { preferences[file: id] }, set: { preferences[file: id] = $0; save() })
    }

    private func choice(_ title: String, _ selected: Binding<Int>, _ choices: [String]) -> some View {
        Picker(uiString(title), selection: selected) {
            ForEach(choices.indices, id: \.self) { i in Text(uiString(choices[i])).tag(i) }
        }
    }

    private func preset(_ label: String, _ selected: Binding<Int>, gif: Bool) -> some View {
        Picker(uiString(label), selection: selected) {
            ForEach(0..<3, id: \.self) { i in
                let options = RecordingOptions(gif: gif, preset: i, cursor: true)
                let size = options.maxWidth == 0 ? uiString("до 4K") : "\(options.maxWidth) px"
                Text("\(uiString(["Компактный", "Баланс", "Высокое качество"][i])) · \(options.fps) \(uiString("кадр/с")) · \(size)").tag(i)
            }
        }
    }

    var body: some View {
        Form {
            switch page {
            case .general:
                Section("Запуск и история") {
                    Toggle("При запуске показывать только значок в строке меню", isOn: $quiet)
                    toggle("Хранить историю файлов", HISTORY_ON)
                    toggle("Звук снимка", CAPTURE_SOUND)
                    toggle("Звук завершения действия", ACTION_SOUND)
                }
                Section("Профили захвата") {
                    choice("Профиль", $profile, ["Стандартный", "Буфер", "Файл"])
                    HStack {
                        Button("Применить") { preferences.selectProfile(profile); save() }
                        Button("Запомнить") { preferences.storeProfile(profile) }
                    }
                }
                browserSettings
                transferSettings
                Section { CaptureDiagnostics() }
            case .region:
                Section("Редактор") {
                    ToolStrip(tools: ToolbarOrder(order).visible)
                    Button("Настроить панель…") { navigate(.toolbar) }
                    toggle("Быстрый снимок при отпускании мыши", QUICK)
                    if preferences[QUICK] == 1 {
                        Toggle("Показывать ✓ и × при быстром снимке", isOn: $showQuickActions)
                    }
                    Text(uiString(preferences[QUICK] == 1 ? "Удерживайте пробел при отпускании мыши, чтобы остаться в редакторе." :
                         "После выделения добавьте разметку. Enter сохраняет результат, Esc отменяет снимок."))
                        .foregroundStyle(.secondary)
                }
                Section {
                    toggle("Лупа при выделении", MAGNIFIER)
                    if preferences[MAGNIFIER] == 1 {
                        Picker("Увеличение", selection: $loupeSize) {
                            ForEach(CaptureLoupe.sizes, id: \.self) { size in
                                Text("\(size)×").tag(size)
                            }
                        }.pickerStyle(.segmented)
                        Toggle("Сетка пикселей", isOn: $loupeGrid)
                        Text("Колесо меняет увеличение лупы. Стрелки сдвигают рамку на один пиксель.").foregroundStyle(.secondary)
                    }
                    Text("M переключает лупу на время снимка. Нажмите H, чтобы начать выделение под панелью.")
                        .foregroundStyle(.secondary)
                }
                Section("Выделение") {
                    LabeledContent("Затемнение") {
                        Slider(value:Binding(get:{ Double(dimming) },set:{ dimming = Int($0) }),in:0...90,step:1)
                        Text("\(dimming)%").monospacedDigit().frame(width:46)
                    }
                    Toggle("Убирать панель за границы выделения", isOn:$avoidSelection)
                    Text(uiString("Скопировать текст области") + " · ⌘T").foregroundStyle(.secondary)
                    Stepper(delay == 0 ? uiString("Без задержки") : "\(uiString("Задержка снимка")) — \(delay) \(uiString("с"))",value:$delay,in:0...10)
                    Toggle("Исключать окна Центра уведомлений",isOn:$excludeNotifications)
                    #if arch(arm64)
                    Toggle("Захватывать HDR на Apple Silicon",isOn:$hdr)
                    if hdr { Text("Для HDR используйте PNG без разметки и увеличения. Редактор и JPEG работают в стандартном диапазоне.").foregroundStyle(.secondary) }
                    #endif
                    toggle("Выделять окно по щелчку", DETECT)
                    Toggle("Умные направляющие", isOn: $smartGuides)
                    Text("При перемещении удерживайте ⌥ для копии или ⌃ для отключения привязки. ⌘0 возвращает исходный масштаб.").foregroundStyle(.secondary)
                    choice("Пропорции области", value(FRAME_RATIO), ["Свободно", "1:1", "4:3", "16:9", "9:16"])
                    toggle("Показывать курсор", CURSOR)
                    toggle("Снимать тень окна", SHADOW)
                }
                Section("После захвата") {
                    Toggle("Показывать миниатюру снимка", isOn: $showPreview)
                        .onChange(of: showPreview) { changed() }
                    Button("Настроить миниатюру…") { navigate(.after) }
                }
            case .toolbar:
                Section("Вид панели") {
                    Toggle("Повышенный контраст значков", isOn: Binding(get: { preferences.toolbarContrast }, set: {
                        preferences.toolbarContrast = $0
                        save()
                    }))
                    corners(toolbar: true)
                }
                ToolSettings()
            case .keys:
                Section { toggle("Глобальные сочетания клавиш", KEYS) }
                Section("Команды") { ShortcutSettings(changed: changed, enabled: preferences[KEYS] == 1) }
            case .after:
                Section("Результат снимка") {
                    if preferences[COPY] == 1 {
                        Toggle("Упрощённый фильтр PNG для больших снимков",isOn:$fastPNG)
                        if fastPNG { Text("Качество сохраняется. Размер файла может увеличиться.").foregroundStyle(.secondary) }
                    }
                    toggle("Сохранять файл", SAVE)
                    toggle("Копировать изображение", COPY)
                    if preferences[COPY] == 1 {
                        Toggle("Очищать буфер обмена по таймеру", isOn: Binding(
                            get: { preferences.clearClipboard },
                            set: { preferences.clearClipboard = $0; save() }
                        ))
                        if preferences.clearClipboard {
                            Picker("Удалять снимок через", selection: Binding(
                                get: { preferences.clipboardSeconds },
                                set: { preferences.clipboardSeconds = $0; save() }
                            )) {
                                ForEach(Preferences.clipboardIntervals, id: \.self) { seconds in
                                    Text(seconds < 60 ? "\(seconds) \(uiString("с"))" : "\(seconds / 60) \(uiString("мин."))").tag(seconds)
                                }
                            }
                            Text("ShareY удалит только свой снимок, если вы ничего не скопируете после него. Таймер работает, пока приложение запущено.")
                                .font(.callout).foregroundStyle(.secondary)
                        }
                    }
                }
                PreviewSettings(changed: changed, showExample: showPreviewExample)
                DeliverySettings()
            case .files: fileSettings
            case .format: formatSettings
            case .video:
                Section("Профили записи") {
                    preset("MP4", $video, gif: false)
                    preset("GIF", $gif, gif: true)
                    toggle("Показывать курсор", CURSOR)
                }
                RecordingSettings()
                Section("Уведомления") { toggle("Звук завершения действия", ACTION_SOUND) }
            case .appearance: appearanceSettings
            default: EmptyView()
            }
        }
        .formStyle(.grouped)
        .scrollContentBackground(.hidden)
        .padding(.horizontal, max(0, inset - 20))
    }

    @ViewBuilder private func corners(toolbar: Bool) -> some View {
        let radius = toolbar ? preferences.toolbarRadius : preferences[RADIUS]
        let inherited = toolbar ? Int(preferences.corner(10)) : 10
        let selection = Binding<Int>(get: { radius }, set: { value in
            if toolbar { preferences.toolbarRadius = value }
            else { preferences[RADIUS] = value }
            save()
        })
        Toggle(uiString(toolbar ? "Скругление как в приложении" : "Стандартное скругление"),
               isOn: Binding(get: { radius < 0 }, set: { selection.wrappedValue = $0 ? -1 : inherited }))
        if radius >= 0 {
            HStack(spacing: 12) {
                RoundedRectangle(cornerRadius: CGFloat(radius)).fill(Color.accentColor)
                    .frame(width: 52, height: 32).accessibilityHidden(true)
                Slider(value: Binding(get: { Double(radius) }, set: { selection.wrappedValue = Int($0.rounded()) }),
                       in: 0...20, step: 1) { Text("Скругление") }
                Text("\(radius * 5) %").monospacedDigit().frame(width: 52,alignment:.trailing)
            }
        }
    }

    @ViewBuilder private var appearanceSettings: some View {
        Section("Оформление") {
            choice("Режим", value(MODE), ["Системный", "Светлый", "Тёмный"])
            corners(toolbar: false)
            choice("Плотность",value(COMPACT),["Обычная","Плотная"])
            Picker("Шрифт",selection:value(FACE_OPT)) {
                ForEach(Preferences.faces.keys.sorted(),id:\.self) { id in
                    Text(uiString(Preferences.faces[id]!)).tag(id)
                }
            }
            HStack {
                ColorPicker("Акцент",selection:Binding(get:{ Color(nsColor:preferences.palette(2,light:scheme == .light)) },set:{ color in
                    guard let rgb = NSColor(color).usingColorSpace(.sRGB) else { return }
                    preferences.activatePalette(light:scheme == .light)
                    let r = Int((rgb.redComponent*255).rounded())
                    let g = Int((rgb.greenComponent*255).rounded())
                    let b = Int((rgb.blueComponent*255).rounded())
                    preferences[ACCENT] = r | (g << 8) | (b << 16)
                    save()
                }),supportsOpacity:false)
                Button("Из темы") {
                    preferences.activatePalette(light:scheme == .light)
                    preferences[ACCENT] = 16777216
                    save()
                }
            }
            SidebarPreferences()
            Toggle("Единый фон окна и шапки", isOn: $unifiedHeader)
            Toggle("Боковая панель в стиле macOS", isOn: $systemSidebar)
            Button("Использовать оформление macOS") {
                preferences[MODE] = 0
                preferences[RADIUS] = -1
                preferences.toolbarRadius = -1
                editorIcons = -1
                icons = IconPack.apple.id
                unifiedHeader = true
                systemSidebar = true
                save()
            }
        }
        IconPackSettings()
        Section("Галерея тем") {
            Text("Палитры светлого и тёмного режимов сохраняются отдельно. Наведите указатель для просмотра.").foregroundStyle(.secondary)
            HStack {
                Button("Импорт темы…") { transferTheme(load:true) }
                Button("Экспорт темы…") { transferTheme(load:false) }
            }
            if let error { Text(error).foregroundStyle(.red) }
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 158), spacing: 9)], spacing: 9) {
                ForEach(Preferences.themes, id: \.self) { id in
                    themeButton(id)
                }
            }.padding(.vertical, 7)
        }
    }

    private func transferTheme(load:Bool) {
        do {
            if load {
                let panel = NSOpenPanel()
                guard panel.runModal() == .OK,let url = panel.url else { return }
                let info = try url.resourceValues(forKeys:[.fileSizeKey,.isRegularFileKey])
                guard info.isRegularFile == true,(info.fileSize ?? 4097) <= 4096 else { throw CocoaError(.fileReadTooLarge) }
                try preferences.importAppearance(String(contentsOf:url,encoding:.utf8))
                save()
            } else {
                let panel = NSSavePanel()
                panel.nameFieldStringValue = "ShareY-Theme.ini"
                guard panel.runModal() == .OK,let url = panel.url else { return }
                try preferences.appearanceFile(light:scheme == .light).write(to:url,atomically:true,encoding:.utf8)
            }
            error = nil
        } catch { self.error = error.localizedDescription }
    }

    private func themeButton(_ id: Int) -> some View {
        var preview = preferences
        let light = scheme == .light
        preview.chooseTheme(id,light:light)
        let ink = Color(nsColor: preview.palette(1, light: light))
        let accent = Color(nsColor: preview.palette(2, light: light))
        return Button { preferences.chooseTheme(id,light:light); save() } label: {
            HStack {
                Circle().fill(accent).frame(width: 13, height: 13)
                Text(sharedName(syThemeName(UInt32(id)))).foregroundStyle(ink)
                Spacer(minLength: 0)
                if preferences.colorValue(THEME,light:light) == id { ShareGlyph("check", 14).foregroundStyle(accent) }
            }.padding(10).background(Color(nsColor: preview.palette(0, light: light)), in: RoundedRectangle(cornerRadius: preferences.corner(9)))
                .overlay(RoundedRectangle(cornerRadius: preferences.corner(9)).stroke(preferences.colorValue(THEME,light:light) == id ? accent : Color.clear))
        }.buttonStyle(WorkspaceButton.plain)
            .onHover { hovering in
                if hovering { previewTheme = id } else if previewTheme == id { previewTheme = nil }
            }
            .onDisappear { if previewTheme == id { previewTheme = nil } }
    }

    @ViewBuilder private var fileSettings: some View {
            Section("Хранение") {
                Picker("Перемещать старые снимки в Корзину",selection:$expireDays) {
                    Text("Никогда").tag(0)
                    ForEach([7,30,90],id:\.self) { Text("\($0) \(uiString("дн."))").tag($0) }
                }
                if expireDays > 0 {
                    Text("При запуске проверяются последние 2048 снимков ShareY в основной папке. Только новые снимки с включённой историей и очисткой. Избранные и изменённые файлы сохраняются.").foregroundStyle(.secondary)
                }
                LabeledContent("Папка") {
                    Text(folder.path).lineLimit(1).truncationMode(.middle).help(folder.path)
                    Button("Выбрать…") {
                        let panel = NSOpenPanel()
                        panel.canChooseDirectories = true
                        panel.canChooseFiles = false
                        panel.canCreateDirectories = true
                        if panel.runModal() == .OK, let url = panel.url {
                            folder = url
                            UserDefaults.standard.set(url, forKey: "Folder")
                        }
                    }
                }
            }
            Section("Имена файлов") {
                choice("Подпапка", fileField(FP_DIR), ["ГГГГ-ММ", "ГГГГ-ММ-ДД", "ГГГГ/ММ", "ГГГГ/ММ/ДД", "ГГГГ", "Без подпапки"])
                choice("Имя приложения", fileField(FP_APP), ["Если известно", "Пропустить"])
                choice("Дата", fileField(FP_DATE), ["Нет", "ГГГГ-ММ-ДД", "ДД.ММ.ГГГГ", "ГГГГММДД"])
                choice("Время", fileField(FP_TIME), ["Нет", "ЧЧ-ММ-СС", "ЧЧ-ММ-СС-мс", "ЧЧММСС"])
                choice("Случайные символы", fileField(FP_RANDOM), ["10", "Нет", "4", "6", "8", "12", "16"])
                choice("Разделитель", fileField(FP_JOIN), ["Подчёркивание", "Дефис", "Пробел", "Точка"])
            }
    }
    @ViewBuilder private var formatSettings: some View {
            Section("Изображение") {
                choice("Формат", value(FMT), ["PNG", "JPEG", "Авто"])
                if preferences[FMT] == 2 {
                    Stepper("Переход на JPEG при размере свыше \(preferences[THRESHOLD]) КБ",
                            value: value(THRESHOLD), in: 1...100000, step: 128)
                }
                if preferences[FMT] != 0 {
                    Stepper("Качество JPEG · \(preferences[QUALITY])%", value: value(QUALITY), in: 1...100)
                }
                if RetinaCapture.available {
                    Text("В режиме HiDPI выбор масштаба появляется после получения кадра с повышенной детализацией.")
                        .foregroundStyle(.secondary)
                }
                choice("Пипетка", $colorFormat, ["HEX", "RGB", "HSL"])
            }
    }
    private var browserSettings: some View {
            Section("Расширение ShareY Render") {
                Picker("Браузер", selection: $browser) {
                    ForEach(BrowserHost.vendors, id: \.self) { name in
                        Text(name == "Mozilla" ? "Firefox" : name).tag(name)
                    }
                }.onChange(of: browser) { connection = "" }
                Text("Подключение позволит расширению ShareY Render запускать эту копию ShareY для обработки вкладки.")
                    .font(.caption).foregroundStyle(.secondary)
                HStack {
                    Button("Подключить") { connect(true) }
                    Button("Отключить") { connect(false) }
                    Button("Папка расширения") {
                        if let root = Bundle.main.resourceURL {
                            NSWorkspace.shared.open(root.appending(path: browser == "Mozilla" ? "Browser/Firefox" : "Browser/Chromium"))
                        }
                    }
                }
                if !connection.isEmpty { Text(uiString(connection)) }
            }
    }
    private var transferSettings: some View {
            Section("Общие параметры Windows и macOS") {
                HStack {
                    Button("Импорт INI…") { transfer(importing: true) }
                    Button("Экспорт INI…") { transfer(importing: false) }
                }
                if let error { Text(error).foregroundStyle(.red) }
            }
    }

    private func connect(_ enable: Bool) {
        do {
            try BrowserHost.configure(vendor: browser, enable: enable)
            connection = enable ? "Подключено" : "Отключено"
        } catch { connection = error.localizedDescription }
    }

    private func transfer(importing: Bool) {
        error = nil
        do {
            if importing {
                let panel = NSOpenPanel()
                guard panel.runModal() == .OK, let url = panel.url else { return }
                guard try url.resourceValues(forKeys: [.fileSizeKey]).fileSize ?? 0 <= SY_INI_MAX else {
                    throw CocoaError(.fileReadTooLarge)
                }
                let input = try FileHandle(forReadingFrom:url)
                defer { try? input.close() }
                guard let data = try input.read(upToCount:SY_INI_MAX + 1), data.count <= SY_INI_MAX else {
                    throw CocoaError(.fileReadTooLarge)
                }
                let encoding: String.Encoding = data.starts(with: [255, 254]) || data.starts(with: [254, 255]) ? .utf16 : .utf8
                guard let text = String(data: data, encoding: encoding) else { throw CocoaError(.fileReadCorruptFile) }
                var draft = preferences
                try draft.readINI(text, light:scheme == .light)
                let prompt = NSAlert()
                prompt.messageText = uiString("Импорт INI…")
                prompt.informativeText = uiString("Применить общие настройки из файла? Папки, сочетания клавиш и учётные данные останутся прежними.")
                prompt.addButton(withTitle:uiString("Применить"))
                prompt.addButton(withTitle:uiString("Отмена"))
                guard prompt.runModal() == .alertFirstButtonReturn else { return }
                draft.applyControls(to:.standard)
                preferences = draft
                save()
            } else {
                let panel = NSSavePanel()
                panel.nameFieldStringValue = "ShareY-Settings.ini"
                guard panel.runModal() == .OK, let url = panel.url else { return }
                let text = preferences.ini
                guard !text.isEmpty else { throw CocoaError(.fileWriteUnknown) }
                try text.write(to: url, atomically: true, encoding: .utf8)
            }
        } catch { self.error = error.localizedDescription }
    }
}

private struct RecordingSettings: View {
    @AppStorage("RecordSound") private var system = false
    @AppStorage("RecordMicrophone") private var microphone = false
    @AppStorage("UseHEVC") private var hevc = false
    @AppStorage("Bitrate") private var bitrate = 0
    @AppStorage("VideoFrames") private var fps = 0
    @AppStorage("GifFrames") private var gif = 0
    @AppStorage("VideoWidth") private var width = 0
    @AppStorage("GifWidth") private var gifWidth = 0
    @AppStorage("GIFColors") private var gifColors = 0

    private func choice(_ title:String,_ value:Binding<Int>,_ options:[Int],_ unit:String) -> some View {
        Picker(uiString(title),selection:value) {
            Text("По профилю").tag(0)
            ForEach(options,id:\.self) { n in Text("\(n) \(uiString(unit))").tag(n) }
        }
    }
    var body:some View {
        Section("MP4") {
            Toggle("Системный звук",isOn:$system)
            Toggle("Микрофон",isOn:$microphone)
            Picker("Кодек",selection:$hevc) {
                Text("H.264").tag(false)
                Text("HEVC").tag(true)
            }
            choice("Частота кадров",$fps,[15,24,25,30,50,60],"кадр/с")
            choice("Максимальная ширина",$width,[640,854,960,1280,1600,1920,2560,3840],"px")
            choice("Битрейт",$bitrate,[2,5,10,20,40],"Мбит/с")
            if bitrate != 0 { Text("Ручной битрейт требует повторного кодирования после остановки и дополнительного места на диске.").foregroundStyle(.secondary) }
        }
        Section("GIF без звука") {
            choice("Палитра",$gifColors,[64,128,256],"цветов")
            choice("Частота кадров",$gif,[5,8,10,12,15,20,25,30],"кадр/с")
            choice("Максимальная ширина",$gifWidth,[320,480,640,800,960,1280,1920],"px")
        }
    }
}
