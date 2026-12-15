import CoreGraphics

enum CaptureGeometry {
    static func region(from start: CGPoint, to end: CGPoint, in bounds: CGRect) -> CGRect {
        CGRect(
            x: min(start.x, end.x),
            y: min(start.y, end.y),
            width: abs(start.x - end.x),
            height: abs(start.y - end.y)
        ).intersection(bounds)
    }

    static func pixelSize(for pointSize: CGSize, scale: CGFloat) -> CGSize {
        CGSize(
            width: max(1, (pointSize.width * scale).rounded()),
            height: max(1, (pointSize.height * scale).rounded())
        )
    }
}
