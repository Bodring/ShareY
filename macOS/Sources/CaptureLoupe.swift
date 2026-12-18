import AppKit

// The source uses image pixels, the floating lens uses view points even at
// Retina scale and when the canvas has been zoomed or panned.
struct CaptureLoupe {
    static let sizes = [6, 8, 10, 12]
    let cell: CGFloat
    let gridVisible: Bool
    private var side: CGFloat { 13 * cell }
    var redrawRadius: CGFloat { side + 56 }

    init(size: Int = 8, gridVisible: Bool = true) {
        cell = CGFloat(Self.sizes.contains(size) ? size : 8)
        self.gridVisible = gridVisible
    }

    func frame(at point: CGPoint, in bounds: CGRect, bar: CGRect?, hint: CGRect?) -> CGRect {
        let width = max(104, side + 10), height = side + 32, gap: CGFloat = 18
        let safe = bounds.insetBy(dx: 4, dy: 4)
        guard safe.width >= width, safe.height >= height else { return .null }
        var best = CGRect.null
        var bestCost = CGFloat.infinity
        for y in [point.y - gap - height, point.y + gap] {
            for x in [point.x + gap, point.x - gap - width] {
                let rect = CGRect(x: min(max(x, safe.minX), safe.maxX - width).rounded(),
                                  y: min(max(y, safe.minY), safe.maxY - height).rounded(),
                                  width: width, height: height)
                if rect.insetBy(dx: -4, dy: -4).contains(point) { continue }
                var cost = abs(rect.minX - x) + abs(rect.minY - y)
                if let bar, bar.intersects(rect) { cost += 1000 }
                if let hint, hint.intersects(rect) { cost += 500 }
                if cost < bestCost { best = rect; bestCost = cost }
            }
        }
        return best
    }

    func draw(_ image: CGImage, pixel: CGPoint, in rect: CGRect, context: CGContext) {
        let x = min(image.width - 1, max(0, Int(pixel.x)))
        let y = min(image.height - 1, max(0, image.height - 1 - Int(pixel.y)))
        context.saveGState()
        defer { context.restoreGState() }
        let plate = NSBezierPath(roundedRect: rect, xRadius: 9, yRadius: 9)
        NSColor(white: 0.1, alpha: 0.98).setFill()
        plate.fill()
        NSColor.white.withAlphaComponent(0.55).setStroke()
        plate.stroke()

        // Draw one small crop normally. At a display edge stretch just the
        // outermost row/column so the target pixel stays in the centre.
        let grid = CGRect(x: rect.midX - side / 2, y: rect.maxY - side - 5, width: side, height: side)
        let sample = CGRect(x: x - 6, y: y - 6, width: 13, height: 13)
        let valid = sample.intersection(CGRect(x: 0, y: 0, width: image.width, height: image.height))
        context.interpolationQuality = .none
        func spans(_ start: CGFloat, _ end: CGFloat, _ origin: CGFloat) -> [(CGFloat, CGFloat, CGFloat, CGFloat)] {
            var parts = [(start, end - start, start - origin, end - start)]
            if start > origin { parts.append((start, 1, 0, start - origin)) }
            if end < origin + 13 { parts.append((end - 1, 1, end - origin, origin + 13 - end)) }
            return parts
        }
        for (sx, sw, dx, dw) in spans(valid.minX, valid.maxX, sample.minX) {
            for (sy, sh, dy, dh) in spans(valid.minY, valid.maxY, sample.minY) {
                let source = CGRect(x: sx, y: sy, width: sw, height: sh)
                if let tile = image.cropping(to: source) {
                    context.draw(tile, in: CGRect(x: grid.minX + dx * cell, y: grid.maxY - (dy + dh) * cell,
                                                   width: dw * cell, height: dh * cell))
                }
            }
        }
        if gridVisible {
            context.setStrokeColor(CGColor(gray: 0, alpha: 0.18))
            context.setLineWidth(0.5)
            for i in 1...12 {
                let d = CGFloat(i) * cell
                context.move(to: CGPoint(x: grid.minX + d, y: grid.minY))
                context.addLine(to: CGPoint(x: grid.minX + d, y: grid.maxY))
                context.move(to: CGPoint(x: grid.minX, y: grid.minY + d))
                context.addLine(to: CGPoint(x: grid.maxX, y: grid.minY + d))
            }
            context.strokePath()
        }
        let target = CGRect(x: grid.midX - cell / 2, y: grid.midY - cell / 2, width: cell, height: cell)
        context.setStrokeColor(CGColor(gray: 0, alpha: 1))
        context.stroke(target, width: 3)
        context.setStrokeColor(CGColor(gray: 1, alpha: 1))
        context.stroke(target, width: 1)
        let label = NSAttributedString(string: "\(x), \(y)", attributes: [
            .font: NSFont.monospacedDigitSystemFont(ofSize: 12, weight: .medium), .foregroundColor: NSColor.white
        ])
        label.draw(at: CGPoint(x: (rect.midX - label.size().width / 2).rounded(), y: rect.minY + 6))
    }
}
