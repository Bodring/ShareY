import AppKit

enum CursorStamp: String, CaseIterable {
    case custom, arrow, pointing, open, closed, cross, text, copy, prohibited, columns, rows, zoom

    var title: String {
        switch self {
        case .custom: "Своя стрелка"
        case .arrow: "Стрелка macOS"
        case .pointing: "Ссылка"
        case .open: "Ладонь"
        case .closed: "Захват"
        case .cross: "Перекрестие"
        case .text: "Ввод текста"
        case .copy: "Копирование"
        case .prohibited: "Запрещено"
        case .columns: "По ширине"
        case .rows: "По высоте"
        case .zoom: "Увеличение"
        }
    }

    @MainActor var system: NSCursor? {
        switch self {
        case .custom: nil
        case .arrow: .arrow
        case .pointing: .pointingHand
        case .open: .openHand
        case .closed: .closedHand
        case .cross: .crosshair
        case .text: .iBeam
        case .copy: .dragCopy
        case .prohibited: .operationNotAllowed
        case .columns: .columnResize
        case .rows: .rowResize
        case .zoom: .zoomIn
        }
    }

    @MainActor func hotSpot(in box: CGRect) -> CGPoint {
        guard let system else { return CGPoint(x: box.minX, y: box.maxY) }
        let size = system.image.size
        return CGPoint(x: box.minX + system.hotSpot.x * box.width / size.width,
                       y: box.maxY - system.hotSpot.y * box.height / size.height)
    }

    @MainActor func bounds(at point: CGPoint, height: CGFloat) -> [CGPoint] {
        let size = system?.image.size ?? CGSize(width:22,height:32)
        let box = CGRect(x:0,y:0,width:(height * size.width/size.height).rounded(),height:height)
        let tip = hotSpot(in: box)
        let left = (point.x - tip.x).rounded(), bottom = (point.y - tip.y).rounded()
        return [CGPoint(x:left,y:bottom+height),CGPoint(x:left+box.width,y:bottom)]
    }
}
