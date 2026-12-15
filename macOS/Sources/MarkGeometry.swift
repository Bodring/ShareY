import AppKit

extension CGRect {
    // The Windows frame logic uses a top-left origin. AppKit draws bottom-up.
    func adjusted(grip: Int, delta: CGPoint, ratio: Int = 0, in area: CGRect) -> CGRect {
        let frame = SYBox(left: Int32(minX.rounded()), top: Int32((area.height - maxY).rounded()),
                          right: Int32(maxX.rounded()), bottom: Int32((area.height - minY).rounded()))
        let next = syAdjustFrame(frame, Int32(grip), Int32(delta.x.rounded()), Int32(-delta.y.rounded()),
                                 Int32(ratio), Int32(area.width), Int32(area.height))
        return CGRect(x: CGFloat(next.left), y: area.height - CGFloat(next.bottom),
                      width: CGFloat(next.right - next.left), height: CGFloat(next.bottom - next.top))
    }
}

extension Mark {
    var handles: [(point: CGPoint, grip: Int)] {
        let b = rect
        if tool == .line || tool == .arrow {
            return [(points[0], -1), (points[1], -2)]
        }
        let x: [(CGFloat, Int)] = [(b.minX, GRIP_LEFT), (b.midX, 0), (b.maxX, GRIP_RIGHT)]
        let y: [(CGFloat, Int)] = [(b.minY, GRIP_BOTTOM), (b.midY, 0), (b.maxY, GRIP_TOP)]
        return y.flatMap { py, vertical in
            x.compactMap { px, horizontal -> (CGPoint, Int)? in
                let grip = vertical | horizontal
                return grip == 0 ? nil : (CGPoint(x: px, y: py), grip)
            }
        }
    }

    func handle(at point: CGPoint, tolerance: CGFloat) -> Int? {
        let p = point.applying(transform.inverted())
        let b = rect.insetBy(dx: -tolerance, dy: -tolerance)
        guard b.contains(p) else { return nil }
        var best: Int?
        var distance = tolerance
        for (point, grip) in handles {
            let d = hypot(point.x - p.x, point.y - p.y)
            if d <= distance { best = grip; distance = d }
        }
        if best == nil && tool.crops {
            if abs(p.x - rect.minX) <= tolerance { return GRIP_LEFT }
            if abs(p.x - rect.maxX) <= tolerance { return GRIP_RIGHT }
            if abs(p.y - rect.minY) <= tolerance { return GRIP_TOP }
            if abs(p.y - rect.maxY) <= tolerance { return GRIP_BOTTOM }
        }
        return best
    }

    func hit(_ point: CGPoint, margin: CGFloat) -> Bool {
        let p = point.applying(transform.inverted())
        let tolerance = margin + width/2
        let b = rect.insetBy(dx: -tolerance, dy: -tolerance)
        guard b.contains(p) else { return false }
        switch tool {
        case .arrow, .line, .freehand:
            for (a, end) in zip(points, points.dropFirst()) {
                if sySegmentHit(p.x,p.y,a.x,a.y,end.x,end.y,tolerance) != 0 { return true }
            }
            return false
        case .ellipse, .step:
            let x = (p.x-b.midX)*2/b.width, y = (p.y-b.midY)*2/b.height
            return x*x + y*y <= 1
        default: return true
        }
    }

    func translated(by delta: CGPoint, in area: CGRect) -> Mark {
        var copy = self
        let box = visualBounds
        copy.move(by: CGPoint(x: max(-box.minX, min(area.maxX-box.maxX, delta.x.rounded())),
                              y: max(-box.minY, min(area.maxY-box.maxY, delta.y.rounded()))))
        return copy
    }

    @MainActor func resized(grip: Int, delta: CGPoint, ratio: Int, in area: CGRect) -> Mark {
        if rotation == 0 { return resizedLocally(grip: grip, delta: delta, ratio: ratio, in: area) }
        // Work in the original object's axes. Rotate the centre displacement
        // back into screen space to keep the opposite handle stationary.
        let local = delta.applying(CGAffineTransform(rotationAngle: -rotation))
        var result = resizedLocally(grip: grip, delta: local, ratio: ratio, in: area)
        let b = result.rect
        let center = CGPoint(x:b.midX,y:b.midY)
        let target = center.applying(transform)
        result.move(by: CGPoint(x:target.x-center.x,y:target.y-center.y))
        return result
    }

    @MainActor private func resizedLocally(grip: Int, delta: CGPoint, ratio: Int, in area: CGRect) -> Mark {
        var copy = self
        let before = rect
        if grip < 0 {
            let index = grip == -1 ? 0 : 1
            let origin = points[1-index]
            var p = CGPoint(x: points[index].x + delta.x, y: points[index].y + delta.y)
            if ratio == 1 { p = Self.snap(origin, p) }
            p.x = max(0,min(p.x,area.width))
            p.y = max(0,min(p.y,area.height))
            if hypot(p.x-origin.x,p.y-origin.y) >= 2 { copy.points[index] = p }
            return copy
        }
        let after = before.adjusted(grip: grip, delta: delta, ratio: ratio, in: area)
        if tool == .cursor {
            copy.style.size = min(384,max(8,after.height))
            copy.points = style.cursor.bounds(at: style.cursor.hotSpot(in:after),height:copy.style.size)
            return copy.translated(by:.zero,in:area)
        }
        if tool.caption || tool == .emoji || tool == .step {
            let factor = grip & (GRIP_TOP|GRIP_BOTTOM) == 0
                ? after.width / max(1,before.width) : after.height / max(1,before.height)
            copy.style.size = max(8,min(384,(style.size * factor).rounded()))
            return copy.refit(anchoredAt: grip, in: area)
        }
        copy.points = points.map {
            CGPoint(x: after.minX + ($0.x - before.minX) * after.width / max(1,before.width),
                    y: after.minY + ($0.y - before.minY) * after.height / max(1,before.height))
        }
        return copy
    }

    @MainActor func refit(anchoredAt grip: Int, in area: CGRect) -> Mark {
        var copy = self
        let old = rect
        if tool == .step {
            let side = ceil(max(style.size*1.8, label().size().width + 14))
            copy.points = [.zero, CGPoint(x: side, y: side)]
        } else {
            copy.fitLabel(in: area)
        }
        let b = copy.rect
        let dx = grip & GRIP_LEFT != 0 ? old.maxX - b.maxX :
            grip & GRIP_RIGHT != 0 ? old.minX - b.minX : old.midX - b.midX
        let dy = grip & GRIP_BOTTOM != 0 ? old.maxY - b.maxY :
            grip & GRIP_TOP != 0 ? old.minY - b.minY : old.midY - b.midY
        copy.move(by: CGPoint(x: dx.rounded(), y: dy.rounded()))
        let box = copy.rect
        copy.move(by: CGPoint(x: max(area.minX - box.minX, min(0, area.maxX - box.maxX)),
                              y: max(area.minY - box.minY, min(0, area.maxY - box.maxY))))
        return copy
    }

    static func snap(_ origin: CGPoint, _ point: CGPoint) -> CGPoint {
        let dx = point.x - origin.x, dy = point.y - origin.y
        let angle = (atan2(dy, dx) / (.pi / 4)).rounded() * .pi / 4
        return CGPoint(x: origin.x + cos(angle)*hypot(dx,dy), y: origin.y + sin(angle)*hypot(dx,dy))
    }
}

extension Mark {
    static let rotateGrip = 32

    var transform: CGAffineTransform {
        guard rotation != 0 else { return .identity }
        let box = rect
        return CGAffineTransform(translationX:box.midX,y:box.midY)
            .rotated(by:rotation).translatedBy(x:-box.midX,y:-box.midY)
    }

    var visualBounds: CGRect { rect.applying(transform) }

    var rotatedBox: NSBezierPath {
        let b = rect
        let path = NSBezierPath()
        let matrix = transform
        path.move(to:b.origin.applying(matrix))
        for corner in [CGPoint(x:b.maxX,y:b.minY),CGPoint(x:b.maxX,y:b.maxY),CGPoint(x:b.minX,y:b.maxY)] {
            path.line(to:corner.applying(matrix))
        }
        path.close()
        return path
    }

    // Keep the grab distances in view points even on a Retina canvas. Test
    // in local axes, so each corner's outside quadrant follows the object.
    func objectGrip(at point: CGPoint, scale: CGFloat) -> Int? {
        guard scale > 0 else { return nil }
        if let resize = handle(at: point, tolerance: 6 / scale) { return resize }
        guard !tool.crops else { return nil }
        let local = point.applying(transform.inverted())
        let box = rect
        let dx = (abs(local.x - box.midX) - box.width/2) * scale
        let dy = (abs(local.y - box.midY) - box.height/2) * scale
        // The visible outline is 2 pt outside the shape. A small allowance
        // along each edge makes it easy to approach from either side.
        guard max(dx, dy) > 2, min(dx, dy) >= -4, hypot(dx,dy) <= 20 else { return nil }
        return Self.rotateGrip
    }

    func resizeAngle(grip: Int) -> CGFloat {
        if grip < 0 {
            // Either endpoint of a line/arrow follows the segment itself.
            return rotation + atan2(points[1].y - points[0].y, points[1].x - points[0].x)
        }
        return rotation + CGFloat(syGripDegrees(Int32(grip))) * .pi / 180
    }

    func cornerAngle(at point: CGPoint) -> CGFloat {
        let local = point.applying(transform.inverted())
        let box = rect
        let x: CGFloat = local.x < box.midX ? -1 : 1
        let y: CGFloat = local.y < box.midY ? -1 : 1
        return atan2(y,x) + rotation
    }

    func rotated(from start: CGPoint, to end: CGPoint, snap: Bool) -> Mark {
        let b = rect
        let angle = atan2(end.y-b.midY,end.x-b.midX) - atan2(start.y-b.midY,start.x-b.midX)
        var copy = self
        let next = rotation + angle
        let step = CGFloat.pi/12
        copy.rotation = (snap ? (next/step).rounded()*step : next).remainder(dividingBy:2 * .pi)
        return copy
    }
}
