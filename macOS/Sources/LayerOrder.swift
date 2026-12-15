import AppKit

enum LayerOrder: Int, CaseIterable {
    case front, forward, backward, back

    var title: String {
        switch self {
        case .front: uiString("На передний план")
        case .forward: uiString("На один слой вперёд")
        case .backward: uiString("На один слой назад")
        case .back: uiString("На задний план")
        }
    }

    var towardFront: Bool { self == .front || self == .forward }
    var extreme: Bool { self == .front || self == .back }
    var modifiers: NSEvent.ModifierFlags { extreme ? [.command, .shift] : .command }

    static func shortcut(_ event: NSEvent) -> LayerOrder? {
        let flags = event.modifierFlags.intersection([.command, .shift, .option, .control])
        guard flags == .command || flags == [.command, .shift] else { return nil }
        // Physical bracket keys also work when the Russian layout is active.
        switch event.keyCode {
        case 33: return flags.contains(.shift) ? .back : .backward
        case 30: return flags.contains(.shift) ? .front : .forward
        default: return nil
        }
    }

    func permutation(in marks: [Mark], selection: IndexSet) -> [Int]? {
        let movable: [UInt8] = marks.map { $0.tool.isLayer ? 1 : 0 }
        let selected: [UInt8] = marks.indices.map { selection.contains($0) ? 1 : 0 }
        var order = [Int32](repeating:0,count:marks.count)
        guard syOrderLayers(movable,selected,Int32(marks.count),towardFront ? 1 : 0,
                            extreme ? 1 : 0,&order) != 0 else { return nil }
        return order.map { Int($0) }
    }
}

extension Tool {
    var isLayer: Bool { !crops && self != .spotlight && self != .select }
}
