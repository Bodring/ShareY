import Foundation

// Use the same bundle as SwiftUI for dynamic labels and AppKit controls.
// Keys stay readable in standalone command-line checks without a bundle.
func uiString(_ key: String) -> String {
    Bundle.main.localizedString(forKey: key, value: key, table: nil)
}

func sharedName(_ pointer: UnsafePointer<wchar_t>?) -> String {
    guard let pointer else { return "" }
    return String(decoding: UnsafeBufferPointer(start: UnsafeRawPointer(pointer).assumingMemoryBound(to: UInt32.self),
                                              count: wcslen(pointer)), as: UTF32.self)
}

struct Preferences: Sendable {
    var otherPalette:[Int] {
        get { Self.paletteKeys.map { key in
            let id = Int32(key)
            let value = values["Other"+sharedName(sySettingName(id))] ?? self[key]
            return Int(syPreference(id,Int32(clamping:value)))
        } }
        set { for (key,value) in zip(Self.paletteKeys,newValue) { values["Other"+sharedName(sySettingName(Int32(key)))] = value } }
    }
    var paletteSide:Int {
        get { values["PaletteSide"] ?? 0 }
        set { values["PaletteSide"] = newValue }
    }
    static let paletteKeys = [THEME,PAPER,INK,ACCENT]
    static let captureKeys = [CURSOR, SHADOW, QUICK, DETECT, MAGNIFIER, FRAME_RATIO, SAVE, COPY, FMT, QUALITY, THRESHOLD,
                              CAPTURE_SOUND, EXPORT_SCALE, EXPORT_FILTER, SCALE_ALL]
    static let keys = captureKeys + [ACTION_SOUND, THEME, MODE, HISTORY_ON, KEYS, RADIUS]
    private var values = UserDefaults.standard.dictionary(forKey: "Lite") as? [String: Int] ?? [:]
    static let fileKeys = (0..<FP_COUNT).map { sharedName(syFileKey(UInt32($0))) }

    subscript(file field: Int) -> Int {
        get {
            let value = values[Self.fileKeys[field]] ?? 0
            return (0..<Int(syFileLimit(UInt32(field)))).contains(value) ? value : 0
        }
        set {
            if (0..<Int(syFileLimit(UInt32(field)))).contains(newValue) {
                values[Self.fileKeys[field]] = newValue
            }
        }
    }

    static let clipboardIntervals = (0..<5).map { Int(syClipboardInterval(Int32($0))) }

    var clearClipboard: Bool {
        get { values["ClearClipboard"] == 1 }
        set { values["ClearClipboard"] = newValue ? 1 : 0 }
    }

    var clipboardSeconds: Int {
        get {
            guard let seconds = values["ClipboardSeconds"], Self.clipboardIntervals.contains(seconds) else { return 30 }
            return seconds
        }
        set { values["ClipboardSeconds"] = newValue }
    }

    var clipboardTimeout: Duration? {
        self[COPY] == 1 && clearClipboard ? .seconds(clipboardSeconds) : nil
    }

    // These two settings are stored alongside Radius in Windows [Lite].
    var toolbarRadius: Int {
        get { Int(syPreference(Int32(RADIUS), Int32(clamping:values["ToolbarRadius"] ?? -1))) }
        set { values["ToolbarRadius"] = Int(syPreference(Int32(RADIUS), Int32(clamping:newValue))) }
    }

    var toolbarContrast: Bool {
        get { values["ToolbarIconsContrast"] != 0 }
        set { values["ToolbarIconsContrast"] = newValue ? 1 : 0 }
    }

    func corner(_ standard: CGFloat, toolbar: Bool = false) -> CGFloat {
        let selected = toolbar && toolbarRadius >= 0 ? toolbarRadius : self[RADIUS]
        return selected < 0 ? standard : CGFloat(selected)
    }

    init() {
        if self[SAVE] == 0 && self[COPY] == 0 { self[SAVE] = 1 }
    }

    subscript(key: Int) -> Int {
        get {
            let id = Int32(key)
            guard let value = values[sharedName(sySettingName(id))] else {
                // Leave the capture open for annotation unless quick capture was explicitly enabled.
                if key == QUICK { return 0 }
                return Int(syProfileDefault(-1, id))
            }
            return Int(syPreference(id, Int32(clamping: value)))
        }
        set {
            let id = Int32(key)
            values[sharedName(sySettingName(id))] = Int(syPreference(id, Int32(clamping: newValue)))
        }
    }

    mutating func selectProfile(_ index: Int) {
        for key in Self.captureKeys { self[key] = Int(syProfileDefault(Int32(index), Int32(key))) }
        if index == 0 { self[QUICK] = 0 }
        let stored = UserDefaults.standard.dictionary(forKey: "Preset\(index + 1)") as? [String: Int] ?? [:]
        for key in Self.captureKeys {
            if let value = stored[sharedName(sySettingName(Int32(key)))] { self[key] = value }
        }
        if self[SAVE] == 0 && self[COPY] == 0 { self[COPY] = 1 }
    }

    func storeProfile(_ index: Int) {
        var fields: [String: Int] = [:]
        for key in Self.captureKeys { fields[sharedName(sySettingName(Int32(key)))] = self[key] }
        UserDefaults.standard.set(fields, forKey: "Preset\(index + 1)")
    }

    func save() {
        UserDefaults.standard.set(values, forKey: "Lite")
    }

    mutating func readINI(_ text: String) throws {
        var inSection = false
        var next = self
        var found = false
        for line in text.split(whereSeparator: \.isNewline) {
            let field = line.trimmingCharacters(in: .whitespaces)
            if field.hasPrefix("[") { inSection = field.lowercased() == "[lite]"; continue }
            guard inSection, let separator = field.firstIndex(of: "=") else { continue }
            let name = field[..<separator].trimmingCharacters(in: .whitespaces)
            let fieldName = name.lowercased()
            if ["toolbarradius", "toolbariconscontrast", "clearclipboard", "clipboardseconds"].contains(fieldName) {
                guard let value = Int(field[field.index(after: separator)...].trimmingCharacters(in:.whitespaces)) else {
                    throw CocoaError(.fileReadCorruptFile)
                }
                switch fieldName {
                case "toolbarradius" where (-1...20).contains(value): next.toolbarRadius = value
                case "toolbariconscontrast" where (0...1).contains(value): next.toolbarContrast = value == 1
                case "clearclipboard" where (0...1).contains(value): next.clearClipboard = value == 1
                case "clipboardseconds" where Self.clipboardIntervals.contains(value): next.clipboardSeconds = value
                default: throw CocoaError(.fileReadCorruptFile)
                }
                found = true
                continue
            }
            if let index = Self.fileKeys.firstIndex(where: { $0.caseInsensitiveCompare(name) == .orderedSame }) {
                guard let value = Int(field[field.index(after: separator)...].trimmingCharacters(in: .whitespaces)),
                      (0..<Int(syFileLimit(UInt32(index)))).contains(value) else { throw CocoaError(.fileReadCorruptFile) }
                next[file: index] = value
                found = true
                continue
            }
            guard let key = Self.keys.first(where: {
                sharedName(sySettingName(Int32($0))).caseInsensitiveCompare(name) == .orderedSame
            }) else { continue }
            guard let value = Int(field[field.index(after: separator)...].trimmingCharacters(in: .whitespaces)),
                  Int(syPreference(Int32(key), Int32(clamping: value))) == value else {
                throw CocoaError(.fileReadCorruptFile)
            }
            next[key] = value
            found = true
        }
        guard found, next[SAVE] != 0 || next[COPY] != 0 else { throw CocoaError(.fileReadCorruptFile) }
        self = next
    }

    var ini: String {
        "[Lite]\r\n" + Self.keys.map { "\(sharedName(sySettingName(Int32($0))))=\(self[$0])\r\n" }.joined()
            + "ToolbarRadius=\(toolbarRadius)\r\nToolbarIconsContrast=\(toolbarContrast ? 1 : 0)\r\n"
            + "ClearClipboard=\(clearClipboard ? 1 : 0)\r\nClipboardSeconds=\(clipboardSeconds)\r\n"
            + Self.fileKeys.indices.map { "\(Self.fileKeys[$0])=\(self[file: $0])\r\n" }.joined()
    }
}

struct RecordingOptions: Sendable {
    let gif: Bool
    let fps: Int
    let maxWidth: Int
    let colors: Int
    let cursor: Bool
    let hevc:Bool
    let microphone:Bool
    let systemSound:Bool
    let bitrate:Int

    init(gif: Bool, preset: Int, cursor: Bool, settings:UserDefaults? = nil) {
        hevc = !gif && settings?.bool(forKey:"UseHEVC") == true
        microphone = !gif && settings?.bool(forKey:"RecordMicrophone") == true
        systemSound = !gif && settings?.bool(forKey:"RecordSound") == true
        let rate = settings?.integer(forKey:"Bitrate") ?? 0
        bitrate = !gif && [2,5,10,20,40].contains(rate) ? rate : 0
        self.gif = gif
        self.cursor = cursor
        var prefs = VideoPrefs()
        let index = (0...2).contains(preset) ? preset : VID_BALANCED
        videoSelect(&prefs, gif ? 1 : 0, Int32(index))
        let frameRate = settings?.integer(forKey:gif ? "GifFrames" : "VideoFrames") ?? 0
        let width = settings?.integer(forKey:gif ? "GifWidth" : "VideoWidth") ?? 0
        let fpsKey = Int32(gif ? VID_GIF_FPS : VID_MP4_FPS)
        fps = videoAllowed(fpsKey,Int32(clamping:frameRate)) != 0 ? frameRate : Int(videoValue(&prefs,fpsKey))
        let widthKey = Int32(gif ? VID_GIF_WIDTH : VID_MP4_WIDTH)
        let allowed = videoAllowed(widthKey,Int32(clamping:width)) != 0 || (!gif && width == 3840)
        maxWidth = width > 0 && allowed ? width : Int(videoValue(&prefs,widthKey))
        let requested = settings?.integer(forKey: "GIFColors") ?? 0
        let colorKey = Int32(VID_GIF_COLORS)
        colors = gif && videoAllowed(colorKey, Int32(clamping: requested)) != 0
            ? requested : Int(videoValue(&prefs, colorKey))
    }
}
