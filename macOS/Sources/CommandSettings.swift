import SwiftUI

struct ShortcutSettings: View {
    let changed: () -> Void
    let enabled: Bool
    @State private var assignments = Dictionary(uniqueKeysWithValues: Hotkey.allCases.map { ($0, $0.binding) })
    @State private var error = ""
    @State private var systemBindings = Set<Int>()

    private func assign(_ index: Int, to key: Hotkey) {
        if index >= 0, let duplicate = assignments.first(where: { $0.key != key && $0.value == index }) {
            error = "\(uiString("Сочетание занято")) · \(duplicate.key.title)"
            return
        }
        error = ""
        assignments[key] = index
        UserDefaults.standard.set(index, forKey: key.preference)
        changed()
    }

    var body: some View {
        ForEach(Hotkey.allCases, id: \.self) { key in
            let index = assignments[key] ?? -1
            let count = Hotkey.codes.count
            HStack {
                Text(key.title)
                if enabled && systemBindings.contains(index) {
                    Image(systemName: "exclamationmark.triangle.fill")
                        .foregroundStyle(.orange).help(uiString("Сочетание используется в macOS"))
                }
                Spacer()
                Picker("Модификаторы", selection: Binding(get: { index < 0 ? -1 : index / count }, set: { modifier in
                    assign(modifier < 0 ? -1 : modifier * count + max(0, index) % count, to: key)
                })) {
                    Text("Выкл.").tag(-1)
                    ForEach(Hotkey.combinations.indices, id: \.self) { Text(Hotkey.combinations[$0]).tag($0) }
                }.labelsHidden().frame(width: 90)
                Picker("Клавиша", selection: Binding(get: { max(0, index) % count }, set: { code in
                    assign(max(0, index) / count * count + code, to: key)
                })) {
                    ForEach(Hotkey.letters.indices, id: \.self) { Text(Hotkey.letters[$0]).tag($0) }
                }.labelsHidden().frame(width: 60)
            }
        }
        .onAppear { systemBindings = Hotkey.activeSystemBindings() }
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in
            systemBindings = Hotkey.activeSystemBindings()
        }
        .onReceive(NSWorkspace.shared.notificationCenter.publisher(for:NSWorkspace.didActivateApplicationNotification)) { _ in
            systemBindings = Hotkey.activeSystemBindings()
        }
        if enabled && assignments.values.contains(where: systemBindings.contains) {
            Text("Сочетания с предупреждением уже используются в macOS. Выберите другие клавиши или измените сочетания в настройках клавиатуры Mac.")
                .foregroundStyle(.orange).fixedSize(horizontal: false, vertical: true)
        }
        if !error.isEmpty { Text(error).foregroundStyle(.orange) }
        Button("Восстановить сочетания") {
            for key in Hotkey.allCases {
                UserDefaults.standard.removeObject(forKey: key.preference)
                assignments[key] = key.binding
            }
            error = ""
            changed()
        }
    }
}

struct ToolbarOrder {
    var order = [Tool]()
    var hidden = Set<Tool>()
    var visible: [Tool] { order.filter { !hidden.contains($0) } }

    init(_ encoded: String = UserDefaults.standard.string(forKey: "ToolOrder") ?? "") {
        for token in encoded.split(separator: ",") {
            let off = token.hasPrefix("-")
            let name = off ? token.dropFirst() : token
            guard let tool = Tool(rawValue: String(name)), !order.contains(tool) else { continue }
            order.append(tool)
            if off { hidden.insert(tool) }
        }
        for tool in Tool.ordered where !order.contains(tool) { order.append(tool) }
        if !visible.contains(where: \.crops) { hidden.remove(.regionRectangle) }
    }

    func save(to store: UserDefaults? = .standard) {
        let encoded = order.map { (hidden.contains($0) ? "-" : "") + $0.rawValue }.joined(separator: ",")
        store?.set(encoded, forKey: "ToolOrder")
    }
}

struct ToolSettings: View {
    @State private var tools = ToolbarOrder()
    var body: some View {
        Section {
            ToolStrip(tools: tools.visible)
            ViewThatFits(in:.horizontal) {
                HStack {
                    Text("\(uiString("Инструменты"))   \(tools.visible.count) / \(tools.order.count)").fontWeight(.semibold)
                    Spacer()
                    presets
                }
                VStack(alignment:.leading,spacing:8) {
                    Text("\(uiString("Инструменты"))   \(tools.visible.count) / \(tools.order.count)").fontWeight(.semibold)
                    presets
                }
            }
        }
        Section {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 272), spacing: 22)], spacing: 4) {
                ForEach(tools.order, id: \.self) { tool in
                    HStack(spacing: 8) {
                        Toggle(tool.title, isOn: Binding(get: { !tools.hidden.contains(tool) }, set: { on in
                            if on { tools.hidden.remove(tool) }
                            else if !tool.crops || tools.visible.filter(\.crops).count > 1 { tools.hidden.insert(tool) }
                            tools.save()
                        })).labelsHidden().toggleStyle(.checkbox)
                        .disabled(tool.crops && !tools.hidden.contains(tool) && tools.visible.filter(\.crops).count == 1)
                        ShareGlyph(tool.asset, 17, editor:true)
                        Text(tool.title).lineLimit(1).help(tool.hint)
                        Spacer(minLength: 1)
                        Button("↑") { move(tool, -1) }.disabled(tool == tools.order.first).help("Переместить раньше")
                        Button("↓") { move(tool, 1) }.disabled(tool == tools.order.last).help("Переместить дальше")
                    }.frame(height: 30)
                }
            }.padding(.vertical, 6)
            Text("Порядок меняется стрелками. Оставьте хотя бы один инструмент выделения.")
                .font(.callout).foregroundStyle(.secondary)
        }
    }

    private var presets: some View {
        HStack {
            Button("Все") { tools.hidden.removeAll(); tools.save() }
            Button("Основные") {
                let basic: Set<Tool> = [.regionRectangle, .select, .rectangle, .ellipse, .arrow, .freehand,
                                        .text, .speech, .step, .highlight, .blur, .pixelate]
                tools.hidden = Set(tools.order).subtracting(basic)
                tools.save()
            }
            Button("Сбросить") { tools = ToolbarOrder(""); tools.save() }
        }
    }

    private func move(_ tool: Tool, _ offset: Int) {
        guard let index = tools.order.firstIndex(of: tool), tools.order.indices.contains(index + offset) else { return }
        tools.order.swapAt(index, index + offset)
        tools.save()
    }
}
