import AppKit

extension NSColor {
    var markHex: String {
        let rgb = usingColorSpace(.sRGB) ?? .black
        let channels = [rgb.redComponent, rgb.greenComponent, rgb.blueComponent, rgb.alphaComponent]
        return "#" + channels.map { String(format: "%02X", Int(($0*255).rounded())) }.joined()
    }

    static func markColor(_ string: String) -> NSColor? {
        var hex = string.trimmingCharacters(in: .whitespacesAndNewlines)
        if hex.first == "#" { hex.removeFirst() }
        if hex.count == 3 { hex = hex.map { "\($0)\($0)" }.joined() }
        if hex.count == 6 { hex += "FF" }
        guard hex.count == 8, hex.allSatisfy(\.isHexDigit), let value = UInt32(hex, radix: 16) else { return nil }
        func component(_ shift: Int) -> CGFloat { CGFloat((value >> shift) & 255) / 255 }
        return NSColor(srgbRed: component(24), green: component(16), blue: component(8), alpha: component(0))
    }
}

extension MarkStyle {
    private static func key(_ tool: Tool) -> String { "MarkStyle.v1." + tool.rawValue }

    func save(for tool: Tool, to store: UserDefaults?) {
        // Only formatting. Never persist captions, images, the sampled region or undo history.
        store?.set(fields,forKey:Self.key(tool))
    }

    var fields: [String:Any] {
        ["face": face, "size": Double(size), "bold": bold, "ink": ink.markHex,
                    "fill": fill.markHex, "outline": outline.markHex, "width": Double(thickness),
                    "cursor": cursor.rawValue, "symbol": symbol, "radius": Double(radius), "dash": dash, "strength": Double(strength),
                    "opacity": Double(opacity)]
    }

    mutating func restore(for tool: Tool, from store: UserDefaults?) {
        guard let values = store?.dictionary(forKey: Self.key(tool)) else { return }
        load(values,for:tool)
    }

    mutating func load(_ values:[String:Any],for tool:Tool) {
        func value(_ key: String, _ minValue: CGFloat, _ maxValue: CGFloat, _ fallback: CGFloat) -> CGFloat {
            guard let n = values[key] as? NSNumber, n.doubleValue.isFinite else { return fallback }
            return min(maxValue, max(minValue, CGFloat(n.doubleValue)))
        }
        if let name = values["face"] as? String, !name.isEmpty, name.count <= 128 { face = name }
        if let name = values["cursor"] as? String, let stamp = CursorStamp(rawValue: name) { cursor = stamp }
        if let emoji = values["symbol"] as? String, emoji.count == 1, emoji.utf16.count <= 15 { symbol = emoji }
        size = value("size", 8, 384, size)
        bold = values["bold"] as? Bool ?? bold
        thickness = value("width", [.freehand,.arrow,.line].contains(tool) ? 1 : 0, 40, thickness)
        radius = value("radius", 0, 200, radius)
        strength = value("strength", 1, 50, strength)
        opacity = value("opacity", 0, 1, opacity)
        dash = Int(value("dash", 0, 2, CGFloat(dash)))
        ink = NSColor.markColor(values["ink"] as? String ?? "") ?? ink
        fill = NSColor.markColor(values["fill"] as? String ?? "") ?? fill
        outline = NSColor.markColor(values["outline"] as? String ?? "") ?? outline
    }
}
