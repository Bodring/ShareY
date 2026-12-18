import Foundation

// Keep the table validation in the same toolchain as the macOS app.
let root = URL(filePath: #filePath).deletingLastPathComponent().deletingLastPathComponent()
func read(_ path: String) throws -> String {
    try String(contentsOf: root.appending(path: path), encoding: .utf8)
}
let locales = ["ru", "en", "de", "es", "fr", "zh-Hans"]
let sharedLabels: Set<String> = [
    "По левому краю", "По правому краю", "По верхнему краю", "По нижнему краю",
    "По центру по горизонтали", "По центру по вертикали", "Равные интервалы по горизонтали",
    "Равные интервалы по вертикали", "На передний план", "На задний план", "Заблокировать",
    "Слева внизу", "Справа внизу", "Слева вверху", "Справа вверху", "Расположение", "Скрывать через",
    "Копировать стиль", "Запомнить стиль инструмента", "Ширина", "Открепить", "Сохранить как…", "Закрыть"
]
var common = [[String]]()
for file in ["SettingsWords", "MarkMenu", "AfterUI"] {
    let source = try read("../src/\(file).h")
    for row in source.matches(of: #/\{L"[^"]*"(?:,\s*L"[^"]*"){5}\}/#) {
        let words = row.output.matches(of: #/L"([^"]*)"/#).map { $0.1.components(separatedBy: "\\t")[0] }
        if file == "SettingsWords" || sharedLabels.contains(words[0]) { common.append(words) }
    }
}
precondition(common.count == 30, "Unexpected number of shared labels \(common.count)")
let control = try read("Sources/ControlWindow.swift")
let sections = control.components(separatedBy: "var title:")[0]
var required = Set(sections.matches(of: #/= "([^"]+)"/#).map { String($0.1) })
required.formUnion(control.matches(of: #/state\.status = "([^"]+)"/#).map { String($0.1) })
for file in ["Appearance", "SettingsView", "WorkspaceView", "SourceRender", "Delivery", "ShareY", "CaptureBar",
             "CommandSettings", "LayerOrder", "Hotkeys", "ShotPreview", "Markup", "ShareIcons"] {
    let code = try read("Sources/\(file).swift")
    let labels = #/(?:uiString|Text|Toggle|Button|Section|Picker|Menu|DisclosureGroup|Link|help|add|row|LabeledContent)\("([^"\\\n]*[А-Яа-я][^"\\\n]*)"/#
    required.formUnion(code.matches(of: labels).map { String($0.1) })
}
let decoder = JSONDecoder()
var keys: Set<String>?
for (index, locale) in locales.enumerated() {
    var table = [String: String]()
    let source = try read("Resources/\(locale).lproj/Localizable.strings")
    for line in source.trimmingCharacters(in: .whitespacesAndNewlines).split(omittingEmptySubsequences:false, whereSeparator: \.isNewline) {
        guard let match = line.wholeMatch(of: #/("(?:[^"\\]|\\.)*") = ("(?:[^"\\]|\\.)*");/#)
        else { fatalError("\(locale) \(line)") }
        let key = try decoder.decode(String.self, from: Data(match.1.utf8))
        let value = try decoder.decode(String.self, from: Data(match.2.utf8))
        precondition(!key.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty &&
                     !value.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty && table[key] == nil, "\(locale) \(key)")
        precondition(locale == "ru" ? key == value : !value.contains(#/[А-Яа-яЁё]/#), "\(locale) \(key)")
        table[key] = value
    }
    for row in common { precondition(table[row[0]] == row[index], "\(locale) \(row[0])") }
    let current = Set(table.keys)
    if let keys { precondition(keys == current, "\(locale) \(keys.symmetricDifference(current))") }
    else { keys = current }
    precondition(required.isSubset(of: current), "\(locale) \(required.subtracting(current))")
    print(locale, table.count)
}
