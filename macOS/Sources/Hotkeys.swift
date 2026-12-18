import Carbon
import Foundation

enum Hotkey: UInt32, CaseIterable {
    case region = 1
    case window
    case display
    case recording
    case ocr
    case gif
    case picker
    case repeatRegion

    var commandID: UInt32 {
        switch self {
        case .region: UInt32(SY_REGION)
        case .window: UInt32(SY_WINDOW)
        case .display: UInt32(SY_MONITOR)
        case .recording: UInt32(SY_VIDEO)
        case .gif: UInt32(SY_GIF)
        case .picker: UInt32(SY_PICKER)
        case .repeatRegion: UInt32(SY_REPEAT)
        case .ocr: UInt32(SY_OCR)
        }
    }

    static let letters = Array("1234567890ABCDEFGHIJKLMNOPQRSTUVWXYZ").map(String.init)
    static let codes: [UInt32] = [18, 19, 20, 21, 23, 22, 26, 28, 25, 29,
        0, 11, 8, 2, 14, 3, 5, 4, 34, 38, 40, 37, 46, 45, 31, 35, 12, 15, 1, 17, 32, 9, 13, 7, 16, 6]
    static let combinations = ["⌃⇧", "⌃⌥", "⌥⇧", "⌥⌘", "⇧⌘", "⌃⌘", "⌃⌥⌘"]
    static let masks = [controlKey | shiftKey, controlKey | optionKey, optionKey | shiftKey,
                        optionKey | cmdKey, shiftKey | cmdKey, controlKey | cmdKey, controlKey | optionKey | cmdKey]
    var preference: String { "Shortcut.\(commandID)" }
    var binding: Int {
        let stored = UserDefaults.standard.object(forKey: preference) as? Int ?? Int(rawValue - 1)
        return (-1..<(Self.codes.count * Self.masks.count)).contains(stored) ? stored : Int(rawValue - 1)
    }

    var label: String {
        let index = binding
        guard index >= 0 else { return "" }
        return Self.combinations[index / Self.codes.count] + Self.letters[index % Self.codes.count]
    }

    // Carbon can successfully register a shortcut that still triggers a
    // macOS screenshot. Compare physical key codes, independent of layout.
    static func systemBindings(in records: [[String: Any]]) -> Set<Int> {
        Set(records.compactMap { record in
            guard (record[kHISymbolicHotKeyEnabled as String] as? NSNumber)?.boolValue == true,
                  let code = record[kHISymbolicHotKeyCode as String] as? UInt32,
                  let mask = record[kHISymbolicHotKeyModifiers as String] as? Int,
                  let key = codes.firstIndex(of: code), let modifier = masks.firstIndex(of: mask)
            else { return nil }
            return modifier * codes.count + key
        })
    }

    @MainActor static func activeSystemBindings() -> Set<Int> {
        var keys: Unmanaged<CFArray>?
        guard CopySymbolicHotKeys(&keys) == noErr,
              let records = keys?.takeRetainedValue() as? [[String: Any]] else { return [] }
        return systemBindings(in: records)
    }

    var title: String {
        switch self {
        case .region: uiString("Снимок области")
        case .window: uiString("Снимок активного окна")
        case .display: uiString("Снимок монитора")
        case .recording: uiString("Записать область в MP4")
        case .ocr: uiString("Скопировать текст со снимка")
        case .gif: uiString("Записать область в GIF")
        case .repeatRegion: uiString("Повторить снимок области")
        case .picker: uiString("Пипетка")
        }
    }

    var symbol: String {
        switch self {
        case .region: "viewfinder"
        case .window: "macwindow"
        case .display: "display"
        case .recording: "record.circle"
        case .ocr: "text.viewfinder"
        case .gif: "film"
        case .repeatRegion: "rectangle.dashed"
        case .picker: "eyedropper"
        }
    }
}

@MainActor
final class Hotkeys {
    private static let signature: OSType = 0x5348594D
    private var handler: EventHandlerRef?
    private var registrations: [Hotkey: EventHotKeyRef] = [:]
    private let perform: (Hotkey) -> Void

    init(perform: @escaping (Hotkey) -> Void) {
        self.perform = perform
    }

    func register() -> [Hotkey] {
        unregister()
        var eventType = EventTypeSpec(
            eventClass: OSType(kEventClassKeyboard),
            eventKind: UInt32(kEventHotKeyReleased)
        )
        let target = GetApplicationEventTarget()
        let status = InstallEventHandler(target, { _, event, context in
            guard let event, let context else { return OSStatus(eventNotHandledErr) }
            var identifier = EventHotKeyID()
            let status = GetEventParameter(
                event, EventParamName(kEventParamDirectObject), EventParamType(typeEventHotKeyID),
                nil, MemoryLayout<EventHotKeyID>.size, nil, &identifier
            )
            guard status == noErr else { return OSStatus(eventNotHandledErr) }
            let hotkeys = Unmanaged<Hotkeys>.fromOpaque(context).takeUnretainedValue()
            let receivedID = identifier
            return MainActor.assumeIsolated {
                guard receivedID.signature == Hotkeys.signature,
                      let key = Hotkey.allCases.first(where: { $0.commandID == receivedID.id }) else { return OSStatus(eventNotHandledErr) }
                hotkeys.perform(key)
                return noErr
            }
        }, 1, &eventType, Unmanaged.passUnretained(self).toOpaque(), &handler)
        guard status == noErr else { return Hotkey.allCases }

        return Hotkey.allCases.filter { key in
            let index = key.binding
            guard index >= 0 else { return false }
            var registration: EventHotKeyRef?
            let identifier = EventHotKeyID(signature: Self.signature, id: key.commandID)
            let result = RegisterEventHotKey(
                Hotkey.codes[index % Hotkey.codes.count], UInt32(Hotkey.masks[index / Hotkey.codes.count]),
                identifier, target,
                UInt32(kEventHotKeyExclusive), &registration
            )
            guard result == noErr, let registration else { return true }
            registrations[key] = registration
            return false
        }
    }

    func unregister() {
        for registration in registrations.values { UnregisterEventHotKey(registration) }
        registrations.removeAll()
        if let handler { RemoveEventHandler(handler) }
        handler = nil
    }
}
