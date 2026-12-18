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
    private static let names = (0..<NSET).map { sharedName(sySettingName(Int32($0))) }
    var otherPalette:[Int] {
        get { Self.paletteKeys.map { key in
            let id = Int32(key)
            let value = values["Other"+Self.names[key]] ?? self[key]
            return Int(syPreference(id,Int32(clamping:value)))
        } }
        set { for (key,value) in zip(Self.paletteKeys,newValue) { values["Other"+Self.names[key]] = value } }
    }
    var paletteSide:Int {
        get { values["PaletteSide"] ?? 0 }
        set { values["PaletteSide"] = newValue }
    }
    static let paletteKeys = [THEME,PAPER,INK,ACCENT]
    static let captureKeys = [CURSOR, SHADOW, QUICK, DETECT, MAGNIFIER, FRAME_RATIO, SAVE, COPY, FMT, QUALITY, THRESHOLD,
                              CAPTURE_SOUND, EXPORT_SCALE, EXPORT_FILTER, SCALE_ALL]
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
            guard Self.names.indices.contains(key), let value = values[Self.names[key]] else {
                // Leave the capture open for annotation unless quick capture was explicitly enabled.
                if key == QUICK { return 0 }
                return Int(syProfileDefault(-1, id))
            }
            return Int(syPreference(id, Int32(clamping: value)))
        }
        set {
            let id = Int32(key)
            guard Self.names.indices.contains(key) else { return }
            values[Self.names[key]] = Int(syPreference(id, Int32(clamping: newValue)))
        }
    }

    mutating func selectProfile(_ index: Int) {
        for key in Self.captureKeys { self[key] = Int(syProfileDefault(Int32(index), Int32(key))) }
        if index == 0 { self[QUICK] = 0 }
        let stored = UserDefaults.standard.dictionary(forKey: "Preset\(index + 1)") as? [String: Int] ?? [:]
        for key in Self.captureKeys {
            if let value = stored[Self.names[key]] { self[key] = value }
        }
        if self[SAVE] == 0 && self[COPY] == 0 { self[COPY] = 1 }
    }

    func storeProfile(_ index: Int) {
        var fields: [String: Int] = [:]
        for key in Self.captureKeys { fields[Self.names[key]] = self[key] }
        UserDefaults.standard.set(fields, forKey: "Preset\(index + 1)")
    }

    func save() {
        UserDefaults.standard.set(values, forKey: "Lite")
    }

    // Preview controls and the delay live in @AppStorage outside the Lite
    // dictionary. Keep imports in the draft until the user accepts them.
    private var pendingControls: [String:Int] = [:]

    mutating func readINI(_ text: String, light: Bool? = nil) throws {
        guard text.utf8.count <= SY_INI_MAX else { throw CocoaError(.fileReadTooLarge) }
        var fields = [Int32](repeating: 0, count: SY_INI_COUNT)
        let count = text.utf8.count
        let found = text.withCString {
            syIniParse($0, count, Int32(self[SAVE]), Int32(self[COPY]), &fields)
        }
        guard found > 0 else { throw CocoaError(.fileReadCorruptFile) }
        var next = self
        if Int(fields[MODE]) != SY_INI_MISSING { next[MODE] = Int(fields[MODE]) }
        if let light, Int(fields[MODE]) != SY_INI_MISSING || Int(fields[THEME]) != SY_INI_MISSING {
            next.activatePalette(light: next[MODE] == 0 ? light : next[MODE] == 1)
        }
        for (key, raw) in fields.enumerated() where Int(raw) != SY_INI_MISSING {
            let value = Int(raw)
            switch key {
            case 0..<NSET: next[key] = value
            case SY_INI_BAR_RADIUS: next.toolbarRadius = value
            case SY_INI_CONTRAST: next.toolbarContrast = value == 1
            case SY_INI_CLEAR: next.clearClipboard = value == 1
            case SY_INI_SECONDS: next.clipboardSeconds = value
            case SY_INI_DELAY...SY_INI_DISMISS:
                next.pendingControls[sharedName(syIniName(Int32(key)))] = value
            default: next[file: key - SY_INI_FILE] = value
            }
        }
        self = next
    }

    mutating func applyControls(to defaults: UserDefaults) {
        for (key,value) in pendingControls {
            if key == "ShowPreview" { defaults.set(value == 1,forKey:key) }
            else { defaults.set(value,forKey:key) }
        }
        pendingControls.removeAll()
    }

    func settingsINI(defaults: UserDefaults) -> String {
        var fields = [Int32](repeating: 0, count: SY_INI_COUNT)
        for key in fields.indices where syIniName(Int32(key)) != nil {
            let value: Int
            switch key {
            case 0..<NSET: value = self[key]
            case SY_INI_BAR_RADIUS: value = toolbarRadius
            case SY_INI_CONTRAST: value = toolbarContrast ? 1 : 0
            case SY_INI_CLEAR: value = clearClipboard ? 1 : 0
            case SY_INI_SECONDS: value = clipboardSeconds
            case SY_INI_DELAY...SY_INI_DISMISS:
                let name = sharedName(syIniName(Int32(key)))
                let fallback = key == SY_INI_WIDTH ? 300 : key == SY_INI_DISMISS ? 5 : 0
                let raw = pendingControls[name] ?? (defaults.object(forKey:name) as? Int) ?? fallback
                value = syIniValid(Int32(key), Int32(clamping:raw)) != 0 ? raw : fallback
            default: value = self[file: key - SY_INI_FILE]
            }
            fields[key] = Int32(value)
        }
        var encoded = [CChar](repeating:0, count:SY_INI_BUFFER)
        let length = syIniEncode(fields, &encoded, SY_INI_BUFFER)
        return String(decoding:encoded.prefix(Int(length)).map { UInt8(bitPattern:$0) }, as:UTF8.self)
    }

    var ini: String { settingsINI(defaults:.standard) }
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
