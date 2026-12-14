import SwiftUI
import QuickLookThumbnailing
import QuickLook
import AVFoundation

enum Archive {
    struct Entry: Identifiable, Sendable {
        let url: URL
        let date: Date
        var id: String { url.path }
        var kind: Int {
            switch url.pathExtension.lowercased() {
            case "gif": 2
            case "mov", "mp4", "webm", "mkv", "avi", "m4v": 3
            default: 1
            }
        }
    }

    struct Filter: Equatable, Sendable {
        let words: [String]
        let kind: Int
        let members: Set<String>?
        let dates: Range<Date>?
        let ocr: Bool

        init(query: String, kind: Int, members: Set<String>?, days: Int, ocr: Bool,
             now: Date = Date(), calendar: Calendar = .current) {
            words = query.split(whereSeparator: { $0.isWhitespace }).map(String.init)
            self.kind = kind
            self.members = members
            self.ocr = ocr
            let today = calendar.startOfDay(for: now)
            if days > 0, let first = calendar.date(byAdding: .day, value: 1 - days, to: today),
               let end = calendar.date(byAdding: .day, value: 1, to: today) {
                dates = first..<end
            } else { dates = nil }
        }

        func includes(_ entry: Entry) -> Bool {
            (kind == 0 || entry.kind == kind) &&
            (dates?.contains(entry.date) ?? true) && (members?.contains(entry.id) ?? true)
        }

        func matches(_ text: String) -> Bool {
            words.allSatisfy { text.range(of: $0, options: .caseInsensitive) != nil }
        }

        func needsOCR(_ entry: Entry) -> Bool {
            ocr && !words.isEmpty && entry.kind == 1 && includes(entry) && !matches(entry.url.lastPathComponent)
        }
    }

    static func range(from anchor: String?, to id: String, in files: [Entry]) -> Set<String> {
        guard let anchor, let a = files.firstIndex(where: { $0.id == anchor }),
              let b = files.firstIndex(where: { $0.id == id }) else { return [id] }
        return Set(files[min(a,b)...max(a,b)].map(\.id))
    }

    static func members(_ existing: [String], adding files: [Entry]) -> [String] {
        Set(existing).union(files.map(\.id)).sorted()
    }

    static func containsFolder(_ url: URL, in roots: [URL]) -> Bool {
        let key = url.resolvingSymlinksInPath().standardizedFileURL.path
        return roots.contains { $0.resolvingSymlinksInPath().standardizedFileURL.path == key }
    }

    static func scan(_ folders: [URL]) async throws -> [Entry] {
        var files = [Entry]()
        var seen = Set<String>()
        var visited = [String:Int]()
        let properties: [URLResourceKey] = [.isSymbolicLinkKey, .isRegularFileKey, .isDirectoryKey, .contentModificationDateKey]
        let extensions = Set(["png", "jpg", "jpeg", "gif", "mp4", "mov", "heic", "webp", "tiff", "tif", "bmp", "avif", "webm", "mkv", "avi", "m4v"])
        func visit(_ folder: URL, depth: Int) throws {
            try Task.checkCancellation()
            // Resolve aliases only for deduplication. Favorites and the capture
            // ledger refer to the original paths under the configured root.
            let key = folder.resolvingSymlinksInPath().standardizedFileURL.path
            if let previous = visited[key], previous <= depth { return }
            visited[key] = depth
            let contents = try FileManager.default.contentsOfDirectory(at: folder, includingPropertiesForKeys: properties,
                                                                       options: [.skipsHiddenFiles, .skipsPackageDescendants])
            for url in contents {
                try Task.checkCancellation()
                guard let info = try? url.resourceValues(forKeys: Set(properties)), info.isSymbolicLink != true else { continue }
                if info.isDirectory == true, depth < 3,
                   url.lastPathComponent.wholeMatch(of: /(?:\d{4}(?:-\d{2}(?:-\d{2})?)?|\d{2})/) != nil {
                    try visit(url, depth: depth + 1)
                } else if info.isRegularFile == true, extensions.contains(url.pathExtension.lowercased()),
                          seen.insert(key + "/" + url.lastPathComponent).inserted {
                    files.append(Entry(url: url, date: info.contentModificationDate ?? .distantPast))
                }
            }
        }
        for root in folders where FileManager.default.fileExists(atPath: root.path) {
            try visit(root, depth: 0)
        }
        return files.sorted { $0.date > $1.date }
    }

    static func copy(_ urls: [URL], to folder: URL) async throws {
        var copied = Set<String>()
        for file in urls where copied.insert(file.resolvingSymlinksInPath().standardizedFileURL.path).inserted {
            var index = 1
            var target = folder.appending(path: file.lastPathComponent)
            while true {
                try Task.checkCancellation()
                do {
                    try FileManager.default.copyItem(at: file, to: target)
                    break
                } catch CocoaError.fileWriteFileExists {
                    index += 1
                    let name = file.deletingPathExtension().lastPathComponent
                    target = folder.appending(path: "\(name) (\(index)).\(file.pathExtension)")
                }
            }
        }
    }
}

private struct Thumbnail: View {
    @Environment(\.shareRadius) private var radius
    let file: URL
    @State private var preview: NSImage?

    var body: some View {
        ZStack {
            Color.secondary.opacity(0.08)
            if let preview { Image(nsImage: preview).resizable().scaledToFit() }
            else { ShareGlyph("format",20).foregroundStyle(.secondary) }
        }
        .aspectRatio(1.55, contentMode: .fit)
        .clipShape(RoundedRectangle(cornerRadius: radius ?? 7))
        .task(id: file) {
            #if !LAUNCH_CHECKS
            let request = QLThumbnailGenerator.Request(fileAt: file, size: CGSize(width: 300, height: 200),
                                                       scale: 2, representationTypes: .thumbnail)
            let image = try? await QLThumbnailGenerator.shared.generateBestRepresentation(for: request).nsImage
            if !Task.isCancelled { preview = image }
            #endif
        }
        .onDisappear { preview = nil }
    }
}

struct Gallery: View {
    @Environment(\.shareRadius) private var radius
    let pin: (URL) -> Void
    @State private var previewURL:URL?
    @State private var ocrPreview: Archive.Entry?
    @State private var group = 0
    @State private var applications = [String:String]()
    @State private var searchText = false
    @State private var days = 0
    @State private var resultKey: SearchKey?
    @State private var found = Set<String>()
    @State private var scanning = false
    @FocusState private var typing:Bool
    let stackFilters: Bool
    let stackActions: Bool
    let edit: (URL) -> Void
    let recognize: (URL) -> Void
    @State private var entries: [Archive.Entry] = []
    @State private var search = ""
    @State private var kind = 0
    @State private var album = ""
    @State private var size = 190.0
    @State private var selection = Set<String>()
    @State private var selectionAnchor: String?
    @State private var archiveRevision = UUID()
    @State private var refresh = UUID()
    @State private var error: String?
    @State private var loading = false
    @State private var favorites = Set(UserDefaults.standard.stringArray(forKey: "Favorites") ?? [])
    @State private var albums = UserDefaults.standard.dictionary(forKey: "Albums") as? [String: [String]] ?? [:]
    @State private var folders = UserDefaults.standard.stringArray(forKey: "ExtraFolders") ?? []
    @State private var creating = false
    @State private var newName = ""

    private var searchKey: SearchKey {
        let members: Set<String>? = album.isEmpty ? nil : (album == "*" ? favorites : Set(albums[album] ?? []))
        let filter = Archive.Filter(query: search, kind: kind, members: members, days: days, ocr: searchText)
        return SearchKey(filter: filter, revision: archiveRevision)
    }

    private func results(_ key: SearchKey) -> [Archive.Entry] {
        let includeOCR = key.filter.ocr && key == resultKey
        return entries.filter {
            key.filter.includes($0) && (key.filter.matches($0.url.lastPathComponent) ||
                                        (includeOCR && found.contains($0.id)))
        }
    }

    private var visible: [Archive.Entry] { results(searchKey) }

    private var selected: [Archive.Entry] { visible.filter { selection.contains($0.id) } }

    var body: some View {
        let key = searchKey
        let filtered = results(key)
        let filters = stackFilters ? AnyLayout(VStackLayout(spacing:8)) : AnyLayout(HStackLayout(spacing:8))
        return VStack(spacing: 14) {
            filters {
                HStack(spacing:8) {
                    TextField(searchText ? "Имя или текст" : "Поиск по имени файла", text: $search).focused($typing)
                    searchOptions
                    Picker("Подборка", selection: $album) {
                        Text("Все снимки").tag("")
                        Text("Избранное").tag("*")
                        ForEach(albums.keys.sorted(), id: \.self) { Text($0).tag($0) }
                    }.labelsHidden().frame(width:130)
                }
                HStack(spacing:8) {
                    Picker("Формат", selection: $kind) {
                        Text("Все").tag(0)
                        Text("Фото").tag(1)
                        Text("GIF").tag(2)
                        Text("Видео").tag(3)
                    }.labelsHidden().pickerStyle(.segmented).frame(minWidth:195,maxWidth:stackFilters ? .infinity : 195)
                    Button { refresh = UUID() } label: { ShareGlyph("refresh",15) }.keyboardShortcut("r")
                    folderMenu
                }
            }
            if let error { Text(error).foregroundStyle(.red).textSelection(.enabled) }
            if loading { ProgressView().frame(maxHeight: .infinity) }
            else if filtered.isEmpty {
                ContentUnavailableView("Нет подходящих файлов", systemImage: "photo.on.rectangle")
            } else {
                GeometryReader { grid in
                    let minimum = min(size, max(1, grid.size.width - 4))
                    WorkspaceScroll(leading: 18, trailing: 18) {
                        LazyVGrid(columns: [GridItem(.adaptive(minimum: minimum), spacing: 12)], spacing: 12) {
                            ForEach(groups(filtered),id:\.name) { section in
                                Section {
                                    ForEach(section.files) { entry in tile(entry) }
                                } header: {
                                    if group != 0 { Text(section.name).font(.headline).frame(maxWidth:.infinity,alignment:.leading) }
                                }
                            }
                        }.padding(.vertical, 2)
                    }.padding(.horizontal, -16)
                }
            }
            Divider()
            toolbar(filtered)
        }
        .padding(16).frame(minHeight: 400)
        .task(id: refresh) {
            #if LAUNCH_CHECKS
            entries = (1...20).map {
                Archive.Entry(url:URL(fileURLWithPath:"/Example/ShareY-\($0).png"),date:Date(timeIntervalSince1970:0))
            }
            #else
            guard Preferences()[HISTORY_ON] == 1 else { entries = []; archiveRevision = UUID(); loading = false; return }
            loading = true
            error = nil
            do {
                let roots = [CaptureFiles.directory] + folders.map { URL(fileURLWithPath: $0) }
                let files = try await Archive.scan(roots)
                try Task.checkCancellation()
                applications = await CaptureLedger.shared.applications()
                try Task.checkCancellation()
                entries = files
                archiveRevision = UUID()
                selection.formIntersection(Set(files.map(\.id)))
            } catch is CancellationError { return }
            catch { self.error = error.localizedDescription }
            loading = false
            #endif
        }
        .quickLookPreview($previewURL)
        .sheet(item: $ocrPreview) { OcrPreview(file: $0.url) }
        .background(shortcuts)
        .task(id: key) { await searchImages(key) }
        .onChange(of: key.filter) { clearSelection() }
        .onChange(of: album) { clearSelection() }
        .onChange(of: group) { selectionAnchor = nil }
        .onDisappear { entries = []; found = []; scanning = false; clearSelection() }
        .alert("Название подборки", isPresented: $creating) {
            TextField("Название", text: $newName)
            Button("Создать") {
                let name = newName.trimmingCharacters(in: .whitespacesAndNewlines)
                if !name.isEmpty && name != "*" { addToAlbum(name) }
                newName = ""
            }
            Button("Отмена", role: .cancel) {}
        }
    }

    private func searchImages(_ key: SearchKey) async {
        guard !Task.isCancelled else { return }
        found = []
        resultKey = key
        scanning = false
        let filter = key.filter
        guard filter.ocr, !filter.words.isEmpty, filter.kind == 0 || filter.kind == 1 else { return }
        do { try await Task.sleep(for: .milliseconds(300)) } catch { return }
        scanning = true
        for file in entries {
            if Task.isCancelled { return }
            guard filter.needsOCR(file) else { continue }
            let match = await Task.detached(priority: .utility) {
                guard let text = try? CaptureFiles.recognizeText(in: file.url) else { return false }
                return filter.matches(text)
            }.value
            guard !Task.isCancelled, resultKey == key else { return }
            if match { found.insert(file.id) }
        }
        scanning = false
    }

    private func clearSelection() {
        selection.removeAll()
        selectionAnchor = nil
    }

    private func tile(_ entry: Archive.Entry) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Thumbnail(file: entry.url)
            HStack {
                Text(entry.url.lastPathComponent).lineLimit(1).truncationMode(.middle)
                Spacer()
                Button {
                    if !favorites.insert(entry.id).inserted { favorites.remove(entry.id) }
                    UserDefaults.standard.set(Array(favorites), forKey: "Favorites")
                } label: {
                    ShareGlyph(favorites.contains(entry.id) ? "star-filled" : "star", 15)
                        .foregroundStyle(favorites.contains(entry.id) ? Color.orange : Color.secondary)
                }.buttonStyle(WorkspaceButton.plain)
                .accessibilityLabel(favorites.contains(entry.id) ? "Убрать из избранного" : "В избранное")
            }
            FileSummary(url:entry.url)
            Text(entry.date, format: .dateTime.day().month().year().hour().minute().second())
                .font(.caption).foregroundStyle(.secondary)
        }
        .padding(8)
        .background(selection.contains(entry.id) ? Color.accentColor.opacity(0.19) : Color.clear,
                    in: RoundedRectangle(cornerRadius: radius ?? 10))
        .contentShape(Rectangle())
        .onTapGesture(count: 2) { NSWorkspace.shared.open(entry.url) }
        .onTapGesture {
            typing = false
            if NSEvent.modifierFlags.contains(.shift), let anchor = selectionAnchor {
                let order = groups(visible).flatMap(\.files)
                selection.formUnion(Archive.range(from: anchor, to: entry.id, in: order))
            } else {
                if !selection.insert(entry.id).inserted { selection.remove(entry.id) }
                selectionAnchor = selection.isEmpty ? nil : entry.id
            }
        }
        .contextMenu {
            if ["mp4", "mov", "m4v"].contains(entry.url.pathExtension.lowercased()) { Button("Обрезать видео…") { trim(entry.url) } }
            Button("Быстрый просмотр") { previewURL = entry.url }
            Button("Переименовать…") { rename(entry) }
            Button("Переместить…") { if let folder = chooseFolder() { move(entry,to:folder.appending(path:entry.url.lastPathComponent)) } }
            if entry.kind == 1 {
                Button("Скопировать изображение") { copyImage(entry.url) }
                Button("Закрепить поверх окон") { pin(entry.url) }
            }
            Button("Открыть") { NSWorkspace.shared.open(entry.url) }
            Button("Показать в Finder") { NSWorkspace.shared.activateFileViewerSelecting([entry.url]) }
            if entry.kind == 1 {
                Button("Разметить копию") { edit(entry.url) }
                Button("Распознать текст…") { ocrPreview = entry }
                Button("Скопировать текст") { recognize(entry.url) }
            }
            Button("Скопировать путь") {
                NSPasteboard.general.clearContents()
                NSPasteboard.general.setString(entry.id, forType: .string)
            }
        }
    }

    private func toolbar(_ filtered: [Archive.Entry]) -> some View {
        let files = selection.isEmpty ? [] : filtered.filter { selection.contains($0.id) }
        let actions = stackActions ? AnyLayout(VStackLayout(spacing:8)) : AnyLayout(HStackLayout(spacing:8))
        return actions {
            HStack {
                Text("Выбрано \(files.count) из \(filtered.count)").foregroundStyle(.secondary)
                Button("Разметка") { if let first = files.first { edit(first.url) } }
                    .disabled(files.count != 1 || files.first?.kind != 1)
                Button("Текст (OCR)") { ocrPreview = files.first }
                    .disabled(files.count != 1 || files.first?.kind != 1)
                if stackActions { Spacer(minLength:0) }
            }
            HStack {
                Menu("В подборку") {
                    ForEach(albums.keys.sorted(), id: \.self) { name in Button(name) { addToAlbum(name) } }
                    Button("Новая подборка…") { creating = true }.disabled(albums.count >= 30)
                    if albums[album] != nil {
                        Button("Убрать из подборки") {
                            albums[album]?.removeAll { selection.contains($0) }
                            if albums[album]?.isEmpty == true { albums.removeValue(forKey: album); album = "" }
                            UserDefaults.standard.set(albums, forKey: "Albums")
                        }
                    }
                }.fixedSize().disabled(files.isEmpty)
                Menu("Экспорт") {
                    Button("Копировать в папку…") {
                    guard let folder = chooseFolder() else { return }
                    Task {
                        do { try await Archive.copy(files.map(\.url), to: folder) }
                        catch { self.error = error.localizedDescription }
                    }
                    }
                    ForEach([720,1080,1920,2560,3840],id:\.self) { limit in
                        Menu("До \(limit) px") {
                            Button("PNG") { batch(files,limit:limit,jpeg:false) }
                            Button("JPEG") { batch(files,limit:limit,jpeg:true) }
                        }.disabled(files.contains { $0.kind != 1 })
                    }
                }.fixedSize().disabled(files.isEmpty)
                Spacer()
                Slider(value: $size, in: 130...480).frame(width: 100).accessibilityLabel("Размер миниатюр")
            }
        }
    }

    private func addToAlbum(_ name: String) {
        albums[name] = Archive.members(albums[name] ?? [], adding: selected)
        UserDefaults.standard.set(albums, forKey: "Albums")
    }

    private func chooseFolder() -> URL? {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.canCreateDirectories = true
        return panel.runModal() == .OK ? panel.url : nil
    }

    private var folderMenu: some View {
        Menu {
            Button("Подключить папку…") {
                let roots = [CaptureFiles.directory] + folders.map { URL(fileURLWithPath: $0) }
                if let url = chooseFolder(), !Archive.containsFolder(url, in: roots) {
                    folders.append(url.path)
                    UserDefaults.standard.set(folders, forKey: "ExtraFolders")
                    refresh = UUID()
                }
            }.disabled(folders.count >= 11)
            ForEach(folders, id: \.self) { folder in
                Button("Отключить \(folder)") {
                    folders.removeAll { $0 == folder }
                    UserDefaults.standard.set(folders, forKey: "ExtraFolders")
                    refresh = UUID()
                }
            }
        } label: { ShareGlyph("folder-add", 16) }.fixedSize().accessibilityLabel("Папки галереи")
    }
}

private struct FileSummary:View {
    let url:URL
    @State private var label = ""
    var body:some View {
        Text(label).font(.caption).foregroundStyle(.secondary).lineLimit(1).task(id:url) {
            #if !LAUNCH_CHECKS
            let target = url
            label = await Task.detached(priority:.utility) { GalleryExport.describe(target) }.value
            #endif
        }
    }
}

extension Gallery {
    private struct SearchKey: Equatable { let filter: Archive.Filter; let revision: UUID }
    private struct Grouped { let name:String; let files:[Archive.Entry] }

    private func groups(_ files:[Archive.Entry]) -> [Grouped] {
        if group == 0 { return [Grouped(name:"",files:files)] }
        let catalog = Dictionary(grouping:files) { entry in
            if group == 1 { return entry.date.formatted(date:.abbreviated,time:.omitted) }
            let app = applications[entry.id] ?? ""
            return app.isEmpty ? "Без приложения" : app
        }
        return catalog.map { Grouped(name:$0.key,files:$0.value) }.sorted {
            group == 1 ? ($0.files.first?.date ?? .distantPast) > ($1.files.first?.date ?? .distantPast) : $0.name < $1.name
        }
    }

    private var searchOptions:some View {
        Menu {
            Button("Выбрать все") {
                selection = Set(visible.map(\.id))
                selectionAnchor = nil
            }.disabled(visible.isEmpty)
            Button("Снять выделение") { clearSelection() }.disabled(selection.isEmpty)
            Divider()
            Toggle("Искать в тексте снимков (OCR)",isOn:$searchText)
            Picker("Дата изменения", selection: $days) {
                Text("Всё время").tag(0)
                Text("Сегодня").tag(1)
                Text("Последние 7 дней").tag(7)
                Text("Последние 30 дней").tag(30)
            }
            Button("Сбросить фильтры") {
                search = ""; searchText = false; kind = 0; days = 0; album = ""
                clearSelection()
            }
            Divider()
            Picker("Группировка",selection:$group) {
                Text("Без группировки").tag(0)
                Text("По дням").tag(1)
                Text("По приложениям").tag(2)
            }
        } label: { Image(systemName:scanning ? "hourglass" : (days > 0 || searchText ? "line.3.horizontal.decrease.circle.fill" : "line.3.horizontal.decrease.circle")) }
            .menuStyle(.borderlessButton).fixedSize().help("Группировка и поиск по тексту")
    }

    @ViewBuilder private var shortcuts:some View {
        if !typing, !creating, !visible.isEmpty {
            Button("Выбрать все") {
                selection = Set(visible.map(\.id))
                selectionAnchor = nil
            }.keyboardShortcut("a").frame(width:0,height:0).clipped().opacity(0).accessibilityHidden(true)
        }
        if !typing, !creating, selected.count == 1, let entry = selected.first {
            HStack {
                Button("Просмотр") { previewURL = entry.url }.keyboardShortcut(.space,modifiers:[])
                if entry.kind == 1 {
                    Button("Копировать") { copyImage(entry.url) }.keyboardShortcut("c")
                    Button("Распознать текст…") { ocrPreview = entry }.keyboardShortcut("t")
                }
            }.frame(width:0,height:0).clipped().opacity(0).accessibilityHidden(true)
        }
    }

    private func copyImage(_ url:URL) {
        guard let image = NSImage(contentsOf:url) else { error = "Изображение недоступно"; return }
        NSPasteboard.general.clearContents()
        if !NSPasteboard.general.writeObjects([image]) { error = CaptureFailure.clipboardUnavailable.localizedDescription }
    }

    private func rename(_ file:Archive.Entry) {
        let alert = NSAlert()
        alert.messageText = "Переименовать файл"
        let field = NSTextField(string:file.url.deletingPathExtension().lastPathComponent)
        field.frame.size = CGSize(width:280,height:24)
        alert.accessoryView = field
        alert.window.initialFirstResponder = field
        alert.addButton(withTitle:"Переименовать")
        alert.addButton(withTitle:"Отмена")
        guard alert.runModal() == .alertFirstButtonReturn else { return }
        let name = field.stringValue.trimmingCharacters(in:.whitespacesAndNewlines)
        guard !name.isEmpty,!name.hasPrefix("."),!name.contains("/"),!name.contains(":") else {
            error = "Недопустимое имя файла"; return
        }
        move(file,to:file.url.deletingLastPathComponent().appending(path:name+"."+file.url.pathExtension))
    }

    private func move(_ entry:Archive.Entry,to url:URL) {
        guard url.path != entry.id else { return }
        do {
            try FileManager.default.moveItem(at:entry.url,to:url)
            if favorites.remove(entry.id) != nil { favorites.insert(url.path) }
            albums = albums.mapValues { $0.map { $0 == entry.id ? url.path : $0 } }
            let defaults = UserDefaults.standard
            defaults.set(Array(favorites),forKey:"Favorites")
            defaults.set(albums,forKey:"Albums")
            for key in ["LastScreenshot","LastRecording"] where defaults.string(forKey:key) == entry.id {
                defaults.set(url.path,forKey:key)
            }
            refresh = UUID()
        } catch { self.error = error.localizedDescription }
    }

    private func batch(_ files:[Archive.Entry],limit:Int,jpeg:Bool) {
        guard let folder = chooseFolder() else { return }
        Task {
            do {
                try await GalleryExport.convert(files.map(\.url),folder:folder,limit:limit,jpeg:jpeg)
                refresh = UUID()
            } catch { self.error = error.localizedDescription }
        }
    }
}

extension Gallery {
    private func trim(_ file:URL) {
        Task {
            do {
                let duration = try await AVURLAsset(url:file).load(.duration).seconds
                guard duration.isFinite,duration > 0 else { throw CocoaError(.fileReadCorruptFile) }
                let alert = NSAlert()
                alert.messageText = "Обрезать копию видео"
                alert.informativeText = String(format:"Начало и конец в секундах. Длительность %.2f с.",duration)
                let start = NSTextField(string:"0")
                let end = NSTextField(string:String(duration))
                let fields = NSStackView(views:[start,end])
                fields.frame.size = CGSize(width:280,height:28)
                fields.distribution = .fillEqually
                alert.accessoryView = fields
                alert.addButton(withTitle:"Сохранить копию")
                alert.addButton(withTitle:"Отмена")
                guard alert.runModal() == .alertFirstButtonReturn else { return }
                guard let a = Double(start.stringValue.replacingOccurrences(of:",",with:".")),
                      let b = Double(end.stringValue.replacingOccurrences(of:",",with:".")),
                      a >= 0, b <= duration, b-a >= 0.1 else { self.error = "Проверьте начало и конец фрагмента"; return }
                let folder = file.deletingLastPathComponent()
                let temp = folder.appending(path:".\(UUID()).mp4")
                defer { try? FileManager.default.removeItem(at:temp) }
                try await MovieTools.assemble([file],to:temp,trim:a...b)
                _ = try CaptureFiles.publish(temp,to:folder.appending(path:file.deletingPathExtension().lastPathComponent+"-clip.mp4"))
                refresh = UUID()
            } catch { self.error = error.localizedDescription }
        }
    }
}
