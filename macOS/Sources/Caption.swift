import AppKit

extension Tool {
    var caption: Bool { self == .text || self == .speech }
    var properties: UInt32 { syToolProperties(Int32((Self.ordered.firstIndex(of: self) ?? -1) + 1)) }
    var styled: Bool { properties != 0 }
    func has(_ property: Int) -> Bool { properties & UInt32(property) != 0 }
}

struct MarkStyle: Equatable {
    var face = "Системный"
    var size: CGFloat = 36
    var bold = true
    var ink = NSColor.systemRed
    var fill = NSColor.clear
    var outline = NSColor.clear
    var thickness: CGFloat = 2
    var radius: CGFloat = 0
    var dash = 0
    var strength: CGFloat = 12
    var opacity: CGFloat = 1
    var cursor: CursorStamp = .custom
    var symbol = sharedName(sySymbol(0))

    @MainActor func attributes(scale: CGFloat) -> [NSAttributedString.Key: Any] {
        let base = NSFont(name: face, size: size * scale)
            ?? NSFontManager.shared.font(withFamily: face, traits: [], weight: 5, size: size * scale)
            ?? NSFont.systemFont(ofSize: size * scale)
        let font = bold ? NSFontManager.shared.convert(base, toHaveTrait: .boldFontMask) : base
        return [.font: font, .foregroundColor: ink]
    }

    var padding: CGSize {
        let edge = outline.alphaComponent > 0 ? thickness : 0
        return CGSize(width: max(8,edge + 2), height: max(4,edge + 2))
    }

}

// Both passes use TextKit's final glyph positions, including font fallback,
// kerning, line breaks, and fractional baselines in the live text view.
final class CaptionLayout: NSLayoutManager {
    var edge: CGFloat = 0
    var outline: NSColor = .clear

    override func showCGGlyphs(_ glyphs: UnsafePointer<CGGlyph>, positions: UnsafePointer<CGPoint>,
                               count: Int, font: NSFont, textMatrix: CGAffineTransform,
                               attributes: [NSAttributedString.Key: Any], in context: CGContext) {
        if edge > 0 && outline.alphaComponent > 0 {
            context.saveGState()
            context.setLineJoin(.round)
            context.setLineWidth(2 * edge)
            context.setStrokeColor(outline.cgColor)
            context.setTextDrawingMode(.stroke)
            super.showCGGlyphs(glyphs, positions:positions, count:count, font:font,
                               textMatrix:textMatrix, attributes:attributes, in:context)
            context.restoreGState()
        }
        super.showCGGlyphs(glyphs, positions:positions, count:count, font:font,
                           textMatrix:textMatrix, attributes:attributes, in:context)
    }
}

extension Mark {
    @MainActor func label(scale: CGFloat = 1) -> NSAttributedString {
        NSAttributedString(string: text, attributes: style.attributes(scale: scale))
    }

    @MainActor func drawCaption(in box: CGRect, context: CGContext) {
        let text = NSTextStorage(attributedString:label())
        let layout = CaptionLayout()
        let container = NSTextContainer(size:CGSize(width:1_000_000,height:1_000_000))
        container.lineFragmentPadding = 0
        layout.edge = style.thickness
        layout.outline = style.outline
        layout.addTextContainer(container)
        text.addLayoutManager(layout)
        let range = layout.glyphRange(for:container)
        context.saveGState()
        defer { context.restoreGState() }
        context.translateBy(x:box.minX + style.padding.width,y:box.maxY - style.padding.height)
        context.scaleBy(x:1,y:-1)
        let previous = NSGraphicsContext.current
        NSGraphicsContext.current = NSGraphicsContext(cgContext:context,flipped:true)
        defer { NSGraphicsContext.current = previous }
        layout.drawGlyphs(forGlyphRange:range,at:.zero)
    }

    @MainActor mutating func fitLabel(in limit: CGRect) {
        let size = label().size()
        let w = ceil(size.width) + 2*style.padding.width, h = ceil(size.height) + 2*style.padding.height
        let x = max(limit.minX, min(points[0].x, limit.maxX - w))
        let y = min(limit.maxY, max(points[0].y, limit.minY + h))
        points = [CGPoint(x: x, y: y), CGPoint(x: x + w, y: y - h)]
    }
}

final class CaptionInput: NSTextView {
    var captionStyle = MarkStyle()
    var unrotatedFrame: CGRect = .zero
    var appliedRotation: CGFloat = 0
    func setStyle(_ style: MarkStyle, scale: CGFloat) {
        captionStyle = style
        if let layout = layoutManager as? CaptionLayout {
            layout.edge = style.thickness * scale
            layout.outline = style.outline
        }
        needsDisplay = true
    }

    var onChange: (() -> Void)?
    var onEnd: ((Bool) -> Void)?

    override func didChangeText() {
        super.didChangeText()
        needsDisplay = true
        onChange?()
    }

    override func shouldChangeText(in affectedCharRange: NSRange, replacementString: String?) -> Bool {
        if let replacementString, affectedCharRange.location != NSNotFound,
           string.utf16.count - affectedCharRange.length + replacementString.utf16.count >= MARK_TEXT { return false }
        return super.shouldChangeText(in: affectedCharRange, replacementString: replacementString)
    }

    override func keyDown(with event: NSEvent) {
        if !hasMarkedText() {
            if event.keyCode == 53, (superview as? MarkCanvas)?.dismissProperties() == true { return }
            if event.keyCode == 53 { onEnd?(false); return }
            if event.keyCode == 36 || event.keyCode == 76 {
                if event.modifierFlags.contains(.shift) { insertNewlineIgnoringFieldEditor(nil) }
                else { onEnd?(true) }
                return
            }
        }
        super.keyDown(with: event)
    }

    override func performKeyEquivalent(with event: NSEvent) -> Bool {
        if event.keyCode == 6 && event.modifierFlags.contains(.command) {
            if event.modifierFlags.contains(.shift) { undoManager?.redo() }
            else { undoManager?.undo() }
            return true
        }
        if event.keyCode == 36 || event.keyCode == 76 || event.keyCode == 53 {
            keyDown(with: event)
            return true
        }
        return super.performKeyEquivalent(with: event)
    }
}
