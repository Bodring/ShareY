import AppKit

@MainActor
enum RotationCursor {
    // The arc follows the corner as the object turns. Reuse the same small
    // set of cursors throughout a drag, including across the ±π boundary.
    private static var cache = [Int: NSCursor]()

    static func at(_ angle: CGFloat) -> NSCursor {
        let step = CGFloat.pi / 8
        let index = (Int(((angle - .pi/2) / step).rounded()) % 16 + 16) % 16
        if let cursor = cache[index] { return cursor }
        let cursor = transformCursor(angle: CGFloat(index) * step, curved: true)
        cache[index] = cursor
        return cursor
    }
}

@MainActor
enum ResizeCursor {
    // Opposite handles share an axis. Five-degree increments keep the
    // endpoint error below half a point and bound the cache to 36 images.
    private static var cache = [Int: NSCursor]()

    static func at(_ angle: CGFloat) -> NSCursor {
        let step = CGFloat.pi / 36
        let index = (Int((angle / step).rounded()) % 36 + 36) % 36
        if let cursor = cache[index] { return cursor }
        let cursor = transformCursor(angle: CGFloat(index) * step, curved: false)
        cache[index] = cursor
        return cursor
    }
}

@MainActor
private func transformCursor(angle: CGFloat, curved: Bool) -> NSCursor {
    let image = NSImage(size: NSSize(width: 24, height: 24), flipped: false) { rect in
        guard let context = NSGraphicsContext.current?.cgContext else { return false }
        context.saveGState()
        defer { context.restoreGState() }
        context.translateBy(x: rect.midX, y: rect.midY)
        context.rotate(by: angle)
        let path = NSBezierPath()
        if curved {
            path.move(to: CGPoint(x: -9, y: -4))
            path.line(to: CGPoint(x: -9, y: 3))
            path.line(to: CGPoint(x: -7, y: 1.6))
            path.curve(to: CGPoint(x: 7, y: 1.6), controlPoint1: CGPoint(x: -4, y: 7),
                       controlPoint2: CGPoint(x: 4, y: 7))
            path.line(to: CGPoint(x: 9, y: 3))
            path.line(to: CGPoint(x: 9, y: -4))
            path.line(to: CGPoint(x: 2.5, y: -1))
            path.line(to: CGPoint(x: 5, y: 0.4))
            path.curve(to: CGPoint(x: -5, y: 0.4), controlPoint1: CGPoint(x: 2.8, y: 4),
                       controlPoint2: CGPoint(x: -2.8, y: 4))
            path.line(to: CGPoint(x: -2.5, y: -1))
        } else {
            path.move(to: CGPoint(x: -10, y: 0))
            for (x, y) in [(-4, 5), (-4, 1), (4, 1), (4, 5), (10, 0),
                           (4, -5), (4, -1), (-4, -1), (-4, -5)] {
                path.line(to: CGPoint(x: x, y: y))
            }
        }
        path.close()
        path.lineJoinStyle = .round
        path.lineWidth = 2.2
        NSColor.white.setStroke()
        path.stroke()
        NSColor.black.setFill()
        path.fill()
        return true
    }
    return NSCursor(image: image, hotSpot: NSPoint(x: 12, y: 12))
}
