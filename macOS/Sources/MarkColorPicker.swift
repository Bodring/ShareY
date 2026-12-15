import AppKit

final class InspectorSlider: NSSlider {
    var tracking: ((Bool) -> Void)?
    override func mouseDown(with event: NSEvent) {
        tracking?(true)
        defer { tracking?(false) }
        super.mouseDown(with: event)
    }
}

// The colour field is local to the inspector. No floating system colour panel
// can end up behind the full-screen capture window.
final class MarkColorPicker: NSView {
    private var hue: CGFloat
    private var saturation: CGFloat
    private var brightness: CGFloat
    private var pickingHue: Bool?
    var tracking: ((Bool) -> Void)?
    private var sliders: [NSSlider] = []
    private var labels: [NSTextField] = []
    var alpha: CGFloat
    var changed: ((NSColor) -> Void)?
    private var square: CGRect { CGRect(x: 0,y: 91,width: bounds.width-28,height: bounds.height-92) }
    private var strip: CGRect { CGRect(x: bounds.width-21,y: 91,width: 19,height: bounds.height-92) }

    init(color: NSColor, frame: CGRect) {
        let rgb = color.usingColorSpace(.sRGB) ?? .black
        hue = rgb.hueComponent
        saturation = rgb.saturationComponent
        brightness = rgb.brightnessComponent
        alpha = rgb.alphaComponent
        super.init(frame: frame)
        for (i,name) in ["R","G","B"].enumerated() {
            let y = 58 - CGFloat(i)*28
            let caption = NSTextField(labelWithString: name)
            caption.frame = CGRect(x: 0,y: y+2,width: 18,height: 18)
            addSubview(caption)
            let slider = InspectorSlider(value: 0,minValue: 0,maxValue: 255,target: self,action: #selector(adjust))
            slider.frame = CGRect(x: 20,y: y,width: bounds.width-58,height: 22)
            slider.tracking = { [weak self] in self?.tracking?($0) }
            slider.isContinuous = true
            slider.setAccessibilityLabel(name)
            addSubview(slider)
            sliders.append(slider)
            let label = NSTextField(labelWithString: "")
            label.font = .monospacedDigitSystemFont(ofSize: 12, weight: .regular)
            label.alignment = .right
            label.frame = CGRect(x: bounds.width-36,y: y+2,width: 36,height: 18)
            addSubview(label)
            labels.append(label)
        }
        update(rgb, notify: false)
    }
    required init?(coder: NSCoder) { nil }

    private func update(_ rgb: NSColor, notify: Bool) {
        let channels = [rgb.redComponent, rgb.greenComponent, rgb.blueComponent]
        for (i,value) in channels.enumerated() {
            sliders[i].integerValue = Int((value*255).rounded())
            labels[i].stringValue = String(sliders[i].integerValue)
        }
        needsDisplay = true
        if notify { changed?(rgb.withAlphaComponent(alpha == 0 ? 1 : alpha)) }
    }

    func synchronize(_ color: NSColor) {
        guard let rgb = color.usingColorSpace(.sRGB) else { return }
        alpha = rgb.alphaComponent
        if rgb.saturationComponent > 0 { hue = rgb.hueComponent }
        saturation = rgb.saturationComponent
        brightness = rgb.brightnessComponent
        update(rgb, notify:false)
    }

    @objc private func adjust() {
        let rgb = NSColor(srgbRed: sliders[0].doubleValue/255,green: sliders[1].doubleValue/255,
                          blue: sliders[2].doubleValue/255,alpha: 1)
        if rgb.saturationComponent > 0 { hue = rgb.hueComponent }
        saturation = rgb.saturationComponent
        brightness = rgb.brightnessComponent
        update(rgb,notify:true)
    }

    override func mouseDown(with event: NSEvent) {
        let p = convert(event.locationInWindow,from:nil)
        guard square.contains(p) || strip.contains(p) else { return }
        tracking?(true)
        pickingHue = strip.contains(p)
        pick(p)
    }

    override func mouseDragged(with event: NSEvent) { pick(convert(event.locationInWindow,from:nil)) }

    override func mouseUp(with event: NSEvent) {
        guard pickingHue != nil else { return }
        pickingHue = nil
        tracking?(false)
    }

    private func pick(_ p: CGPoint) {
        guard let pickingHue else { return }
        if pickingHue {
            if saturation == 0 { saturation = 1 }
            if brightness == 0 { brightness = 1 }
            hue = min(1,max(0,(p.y-strip.minY)/strip.height))
        } else {
            saturation = min(1,max(0,(p.x-square.minX)/square.width))
            brightness = min(1,max(0,(p.y-square.minY)/square.height))
        }
        let color = NSColor(hue:hue,saturation:saturation,brightness:brightness,alpha:1)
        if let rgb = color.usingColorSpace(.sRGB) { update(rgb,notify:true) }
    }

    override func draw(_ dirtyRect: NSRect) {
        let base = NSColor(hue:hue,saturation:1,brightness:1,alpha:1)
        NSGradient(starting:.white,ending:base)?.draw(in:square,angle:0)
        NSGradient(starting:.black,ending:NSColor.black.withAlphaComponent(0))?.draw(in:square,angle:90)
        let rainbow = (0...6).map { NSColor(hue: CGFloat($0)/6,saturation:1,brightness:1,alpha:1) }
        NSGradient(colors: rainbow)?.draw(in:strip,angle:90)
        let dot = NSBezierPath(ovalIn:CGRect(x:square.width*saturation-4,y:square.minY+square.height*brightness-4,width:8,height:8))
        let thumb = NSBezierPath(rect:CGRect(x:strip.minX,y:strip.minY+strip.height*hue-2,width:strip.width,height:4))
        for shape in [dot,thumb] {
            NSColor.black.setStroke()
            shape.lineWidth = 3
            shape.stroke()
            NSColor.white.setStroke()
            shape.lineWidth = 1.5
            shape.stroke()
        }
    }
}
