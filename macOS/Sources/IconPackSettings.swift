import SwiftUI

struct IconPackSettings: View {
    @AppStorage("IconStyle") private var style = 0
    @AppStorage("EditorIconStyle") private var editor = -1
    @AppStorage("SidebarIconSize") private var size = 18
    @AppStorage("CustomIconPack") private var custom = ""
    @AppStorage("CustomIconBase") private var base = 0
    @AppStorage("IconRevision") private var revision = 0
    @AppStorage("IconPreviewSize") private var preview = 22
    @State private var folders: [String] = []
    @State private var issue: String?

    private var choice: Binding<String> {
        Binding(get: { style == IconPack.custom.id ? "pack/" + custom : String(style) }, set: { value in
            if value.hasPrefix("pack/") {
                custom = String(value.dropFirst(5))
                style = IconPack.custom.id
            } else { style = Int(value) ?? 0 }
        })
    }

    var body: some View {
        Section("Значки") {
            Picker("Основной набор",selection:choice) {
                ForEach(IconPack.builtins) { pack in Text(pack.title).tag(String(pack.id)) }
                if !folders.isEmpty { Divider() }
                ForEach(folders,id:\.self) { name in Text(name).tag("pack/" + name) }
                if style == IconPack.custom.id && !folders.contains(custom) {
                    Text(custom + " · недоступен").tag("pack/" + custom)
                }
            }
            if style == IconPack.custom.id {
                Picker("Для отсутствующих значков",selection:$base) {
                    ForEach(IconPack.builtins) { pack in Text(pack.title).tag(pack.id) }
                }
            }
            Picker("Панель редактора",selection:$editor) {
                Text("Как в основном окне").tag(-1)
                Divider()
                ForEach(IconPack.builtins) { pack in Text(pack.title).tag(pack.id) }
            }
            Stepper("Значки боковой панели · \(size) пт",value:$size,in:14...24,step:2)
            VStack(alignment:.leading,spacing:10) {
                HStack {
                    Text("Предпросмотр").fontWeight(.medium)
                    Spacer()
                    Picker("Размер образцов",selection:$preview) {
                        ForEach([16,22,28],id:\.self) { value in Text("\(value)").tag(value) }
                    }.labelsHidden().pickerStyle(.segmented).frame(width:135).help("Размер образцов")
                }
                sample("Окно",["recent","capture","record","eyedropper","region","settings","shortcuts","appearance"],editor:false)
                sample("Редактор",["tool-region-rectangle","tool-select","tool-arrow","tool-freehand","tool-text",
                                    "tool-emoji","tool-cursor","tool-pixelate"],editor:true)
            }.padding(.vertical,4)
            HStack {
                Button("Добавить набор…") { chooseFolder() }
                    .help("Выберите папку набора ShareY с подпапками common или sharey и рисунками SVG или PNG")
                Button("Папка значков") {
                    do {
                        try FileManager.default.createDirectory(at:IconPack.library,withIntermediateDirectories:true)
                        NSWorkspace.shared.open(IconPack.library)
                    } catch { issue = error.localizedDescription }
                }
                Spacer()
                Button { reload() } label: { ShareGlyph("refresh",15) }
                    .help("Перечитать папку значков").accessibilityLabel("Обновить наборы значков")
            }
            if let issue { Text(issue).font(.callout).foregroundStyle(.secondary) }
        }.onAppear { folders = IconPack.installed() }
    }

    private func sample(_ title: String, _ names: [String], editor: Bool) -> some View {
        HStack(spacing:6) {
            Text(title).font(.callout).foregroundStyle(.secondary).frame(width:70,alignment:.leading)
            ForEach(names,id:\.self) { name in
                ShareGlyph(name,CGFloat(preview),editor:editor).frame(maxWidth:42)
            }
        }.frame(height:30)
    }

    private func reload() {
        ShareIcons.clearCache()
        folders = IconPack.installed()
        revision &+= 1
        issue = nil
    }

    private func chooseFolder() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.prompt = "Добавить"
        panel.message = "Выберите папку с common или sharey. ShareY скопирует подходящие SVG и PNG в папку значков."
        guard panel.runModal() == .OK, let folder = panel.url else { return }
        do {
            let installed = try IconPack.install(folder)
            reload()
            choice.wrappedValue = "pack/" + installed
        } catch { issue = error.localizedDescription }
    }
}
