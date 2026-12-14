import AppKit

// A transient frame. No synthetic marks are inserted into the document.
struct MarkGroup {
    let frame: Mark
    private let originals: [(Int,Mark)]

    static func bounds(in marks: [Mark], selected: IndexSet) -> Mark {
        var rect = selected.reduce(CGRect.null) { $0.union(marks[$1].visualBounds) }
        if rect.width < 1 { rect = rect.insetBy(dx:-1,dy:0) }
        if rect.height < 1 { rect = rect.insetBy(dx:0,dy:-1) }
        return Mark(tool:.rectangle, points:[rect.origin,CGPoint(x:rect.maxX,y:rect.maxY)], color:.clear, width:0)
    }

    init(marks: [Mark], selected: IndexSet, frame: Mark) {
        self.frame = frame
        originals = selected.map { ($0,marks[$0]) }
    }

    // Apply a single translation to every mark, even if only one hits an edge.
    static func offset(for box: CGRect, delta: CGPoint, in area: CGRect) -> CGPoint {
        func clamp(_ value: CGFloat, _ lower: CGFloat, _ upper: CGFloat) -> CGFloat {
            max(min(0,lower),min(max(0,upper),value.rounded()))
        }
        return CGPoint(x:clamp(delta.x,area.minX-box.minX,area.maxX-box.maxX),
                       y:clamp(delta.y,area.minY-box.minY,area.maxY-box.maxY))
    }

    func turn(_ marks: inout [Mark], to angle: CGFloat) {
        var relative = frame
        relative.rotation = angle - frame.rotation
        let transform = relative.transform
        for (index,original) in originals {
            var mark = original
            let rect = mark.rect
            let center = CGPoint(x:rect.midX,y:rect.midY)
            let target = center.applying(transform)
            mark.move(by:CGPoint(x:target.x-center.x,y:target.y-center.y))
            mark.rotation = (mark.rotation + relative.rotation).remainder(dividingBy:2 * .pi)
            marks[index] = mark
        }
    }

    func transform(_ marks: inout [Mark], grip: Int, start: CGPoint, end: CGPoint, snap: Bool, in area: CGRect) -> Mark {
        let box = frame.rect
        let delta = CGPoint(x:end.x-start.x,y:end.y-start.y)
        var result = frame
        if grip == GRIP_MOVE {
            let step = Self.offset(for:frame.visualBounds,delta:delta,in:area)
            result.move(by:step)
            for (index,original) in originals {
                var mark = original
                mark.move(by:step)
                marks[index] = mark
            }
        } else if grip == Mark.rotateGrip {
            result = frame.rotated(from:start,to:end,snap:snap)
            turn(&marks,to:result.rotation)
        } else {
            // Project the pointer onto the resize direction to keep rotated
            // shapes, font sizes and distances proportional about the fixed grip.
            let dx: CGFloat = grip & GRIP_LEFT != 0 ? -box.width : grip & GRIP_RIGHT != 0 ? box.width : 0
            let dy: CGFloat = grip & GRIP_BOTTOM != 0 ? -box.height : grip & GRIP_TOP != 0 ? box.height : 0
            let anchor = CGPoint(x:box.midX-dx/2,y:box.midY-dy/2).applying(frame.transform)
            let local = delta.applying(CGAffineTransform(rotationAngle:-frame.rotation))
            var factor = 1 + (dx*local.x + dy*local.y) / max(1,dx*dx+dy*dy)
            let bounds = frame.visualBounds
            var upper: CGFloat = .greatestFiniteMagnitude
            for (distance, room) in [(anchor.x-bounds.minX,anchor.x-area.minX),(bounds.maxX-anchor.x,area.maxX-anchor.x),
                                     (anchor.y-bounds.minY,anchor.y-area.minY),(bounds.maxY-anchor.y,area.maxY-anchor.y)] where distance > 0 {
                upper = min(upper,max(1,room/distance))
            }
            var lower = min(1,3/max(box.width,box.height))
            for (_,mark) in originals where mark.tool.caption || [.emoji,.step,.cursor].contains(mark.tool) {
                lower = max(lower,min(1,8/mark.style.size))
                upper = min(upper,max(1,384/mark.style.size))
            }
            factor = max(lower,min(upper,factor))
            let matrix = CGAffineTransform(translationX:anchor.x,y:anchor.y)
                .scaledBy(x:factor,y:factor).translatedBy(x:-anchor.x,y:-anchor.y)
            result.points = frame.points.map { $0.applying(matrix) }
            for (index,original) in originals {
                var mark = original
                mark.points = original.points.map { $0.applying(matrix) }
                mark.width *= factor
                mark.style.thickness *= factor
                mark.style.radius *= factor
                if mark.tool.caption || [.emoji,.step,.cursor].contains(mark.tool) { mark.style.size *= factor }
                marks[index] = mark
            }
        }
        return result
    }
}
