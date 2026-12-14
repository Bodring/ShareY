import SwiftUI

extension Preferences {
    static let appearanceKeys = (0..<NSET).map { Int(syLookField(Int32($0))) }.filter { $0 >= 0 }
    static let faces = [0:"Системный",2:"Arial",6:"Verdana",7:"Trebuchet MS",8:"Georgia",9:"Consolas",
                        11:"Inter",12:"Roboto",13:"Open Sans",14:"Noto Sans",15:"PT Sans",16:"IBM Plex Sans",
                        18:"Ubuntu Mono",19:"JetBrains Mono",22:"Comic Sans MS",25:"IBM Plex Mono"]

    func colorValue(_ key:Int,light:Bool) -> Int {
        if paletteSide != 0 && paletteSide != (light ? 1 : 2),let i = Self.paletteKeys.firstIndex(of:key) {
            return otherPalette[i]
        }
        return self[key]
    }

    mutating func activatePalette(light:Bool) {
        let next = light ? 1 : 2
        if paletteSide == next { return }
        let prior = Self.paletteKeys.map { self[$0] }
        if paletteSide != 0 {
            let other = otherPalette
            for (key,value) in zip(Self.paletteKeys,other) { self[key] = value }
        }
        otherPalette = prior
        paletteSide = next
    }

    mutating func chooseTheme(_ id:Int,light:Bool) {
        activatePalette(light:light)
        self[THEME] = id
        for key in [ACCENT,PAPER,INK] { self[key] = 16777216 }
    }

    func appearanceFile(light:Bool) -> String {
        var draft = self
        draft.activatePalette(light:self[MODE] == 0 ? light : self[MODE] == 1)
        var lines = ["[ShareY.Appearance.v2]"]
        for key in Self.appearanceKeys { lines.append("\(sharedName(sySettingName(Int32(key))))=\(draft[key])") }
        lines += ["PaletteSide=\(draft.paletteSide)","HasOtherPalette=1"]
        for (key,value) in zip(Self.paletteKeys,draft.otherPalette) {
            lines.append("Other\(sharedName(sySettingName(Int32(key))))=\(value)")
        }
        return lines.joined(separator:"\r\n") + "\r\n"
    }

    mutating func importAppearance(_ content:String) throws {
        let invalid = CocoaError(.fileReadCorruptFile)
        guard content.utf8.count <= 4096 else { throw invalid }
        let body = content.hasPrefix("\u{FEFF}") ? String(content.dropFirst()) : content
        let normalized = body.replacingOccurrences(of:"\r\n",with:"\n")
        guard normalized.utf8.allSatisfy({ $0 == 10 || (32...126).contains($0) }) else { throw invalid }
        let lines = normalized.split(separator:"\n")
        var fontReferences = Set<String>()
        guard let header = lines.first,["[ShareY.Appearance.v1]","[ShareY.Appearance.v2]","[ShareX-Lite.Appearance.v1]"].contains(String(header)) else { throw invalid }
        var fields:[String:Int] = [:]
        for line in lines.dropFirst() {
            let parts = line.split(separator:"=",omittingEmptySubsequences:false)
            guard parts.count == 2 else { throw invalid }
            let key = String(parts[0])
            if ["BodyFontSHA256","HeadingFontSHA256"].contains(key) {
                guard fontReferences.insert(key).inserted, parts[1].count == 64,
                      parts[1].allSatisfy(\.isHexDigit) else { throw invalid }
                continue // Local font references never trigger a file lookup on another system.
            }
            let digits = parts[1].hasPrefix("-") ? parts[1].dropFirst() : parts[1]
            guard fields[key] == nil, (1...9).contains(digits.count), digits.allSatisfy(\.isNumber),
                  let value = Int(parts[1]) else { throw invalid }
            if ["RaisedButtons","FillOnly"].contains(key), parts[1] != "1" { throw invalid }
            fields[key] = value
        }
        var draft = self
        func read(_ key:Int,_ prefix:String = "") throws -> Int {
            let id = Int32(key)
            guard let value = fields.removeValue(forKey:prefix+sharedName(sySettingName(id))) else {
                if prefix.isEmpty,[HEAD_FACE,ACCENT_TITLES,PIXEL_STEP].contains(key) { return Int(syProfileDefault(-1,id)) }
                throw invalid
            }
            guard Int(syPreference(id,Int32(clamping:value))) == value else { throw invalid }
            return value
        }
        for key in Self.appearanceKeys { draft[key] = try read(key) }
        draft.otherPalette = [draft[THEME],16777216,16777216,16777216]
        draft.paletteSide = 0
        if header == "[ShareY.Appearance.v2]" {
            guard let side = fields.removeValue(forKey:"PaletteSide"), [1,2].contains(side),
                  draft[MODE] == 0 || draft[MODE] == side,
                  let has = fields.removeValue(forKey:"HasOtherPalette"),[0,1].contains(has) else { throw invalid }
            draft.paletteSide = side
            draft.otherPalette = has == 1 ? try Self.paletteKeys.map { try read($0,"Other") } : [draft[THEME],16777216,16777216,16777216]
        }
        guard fields.allSatisfy({ ["RaisedButtons","FillOnly"].contains($0.key) && $0.value == 1 }) else { throw invalid }
        self = draft
    }
}

struct SidebarLayout {
    static let sections = SectionID.allCases.filter { ![.capture,.record,.gallery,.toolbar].contains($0) }
    let order:[SectionID]
    let hidden:Set<SectionID>
    init(_ value:String) {
        var list:[SectionID] = []
        var off = Set<SectionID>()
        for token in value.split(separator:",") {
            let key = token.hasPrefix("-") ? String(token.dropFirst()) : String(token)
            guard let item = Self.sections.first(where:{ $0.icon == key }),!list.contains(item) else { continue }
            list.append(item)
            if token.hasPrefix("-") && item != .appearance { off.insert(item) }
        }
        order = list + Self.sections.filter { !list.contains($0) }
        hidden = off
    }
    var visible:[SectionID] { order.filter { !hidden.contains($0) } }
    static func encode(_ list:[SectionID],_ hidden:Set<SectionID>) -> String {
        list.map { (hidden.contains($0) ? "-" : "")+$0.icon }.joined(separator:",")
    }
}

struct SidebarPreferences:View {
    @AppStorage("SidebarSections") private var value = ""
    @AppStorage("CompactWindow") private var compact = false
    var body:some View {
        let layout = SidebarLayout(value)
        Toggle("Компактное окно",isOn:$compact)
        DisclosureGroup("Разделы настроек в боковой панели") {
            ForEach(layout.order,id:\.self) { section in
                HStack {
                    Image(systemName:"line.3.horizontal")
                    Toggle(section.title,isOn:Binding(get:{ !layout.hidden.contains(section) }, set:{ active in
                        var hidden = layout.hidden
                        if active { hidden.remove(section) } else { hidden.insert(section) }
                        value = SidebarLayout.encode(layout.order,hidden)
                    })).disabled(section == .appearance)
                }
                .frame(minHeight: 28)
                .draggable("ShareY.section."+section.icon)
                .dropDestination(for:String.self) { strings,_ in
                    guard let from = layout.order.firstIndex(where:{ "ShareY.section."+$0.icon == strings.first }),
                          let to = layout.order.firstIndex(of:section),from != to else { return false }
                    var list = layout.order
                    list.insert(list.remove(at:from),at:to)
                    value = SidebarLayout.encode(list,layout.hidden)
                    return true
                }
            }
            Button("Восстановить порядок") { value = "" }
        }
    }
}
