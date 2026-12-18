import CoreGraphics

// Ratios are relative to the original capture, never rounded percentages.
// A 2560/1920 step must produce exactly 2560 pixels, not 2554 or 2573.
enum RetinaScale {
    static func choices(pixels: CGSize, backing: CGFloat) -> [CGFloat] {
        let long = max(pixels.width,pixels.height), short = min(pixels.width,pixels.height)
        guard backing == 1, long.isFinite, short.isFinite, short > 0 else { return [1] }
        // 5K is a ShareY output budget, not a claim about the panel or OS.
        let limit = min(2,5120/long,2880/short)
        guard limit >= 1.005, (limit*long).rounded() > long else { return [1] }
        var result: [CGFloat] = [1]
        // Intermediate short-edge targets work in both orientations. Avoid
        // nearly identical entries when the display is close to a target.
        for target: CGFloat in [720,1080,1440] {
            let ratio = target/short
            if ratio >= result.last! * 1.08, ratio * 1.08 <= limit { result.append(ratio) }
        }
        result.append(limit)
        return result
    }

    static func size(_ size: CGSize, at factor: CGFloat) -> CGSize {
        CGSize(width:(size.width*factor).rounded(),height:(size.height*factor).rounded())
    }

    static func distinct(_ choices:[CGFloat], for size:CGSize) -> [CGFloat] {
        var result = [CGFloat]()
        for choice in choices {
            if let last = result.last, self.size(size,at:last) == self.size(size,at:choice) { continue }
            result.append(choice)
        }
        return result
    }
}
