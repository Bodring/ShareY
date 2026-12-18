import AppKit
import ImageIO

// A versioned, data-only plist. Never unarchive classes or resolve external URLs.
@MainActor
enum MarkProject {
    static func encode(_ image:CGImage,_ marks:[Mark]) throws -> Data {
        var remaining = PROJECT_PIXELS
        func charge(_ picture:CGImage) throws {
            guard (1...32768).contains(picture.width), (1...32768).contains(picture.height),
                  picture.width * picture.height <= remaining else { throw CaptureFailure.pngEncoding }
            remaining -= picture.width * picture.height
        }
        guard marks.count <= MAX_MARKS else { throw CaptureFailure.pngEncoding }
        try charge(image)
        var pictures = [ObjectIdentifier:Data]()
        let entries = try marks.map { mark in
            guard mark.text.utf16.count < MARK_TEXT, (2...MARK_PATH).contains(mark.points.count) else {
                throw CaptureFailure.pngEncoding
            }
            var item:[String:Any] = ["tool":mark.tool.rawValue,"text":mark.text,"style":mark.style.fields,
                "width":Double(mark.width),"ink":mark.color.markHex,"rotation":Double(mark.rotation),
                "locked":mark.locked,"points":mark.points.map { [Double($0.x),Double($0.y)] }]
            if let source = mark.source { item["source"] = [Double(source.x),Double(source.y)] }
            if let picture = mark.picture {
                guard let cg = picture.cgImage(forProposedRect:nil,context:nil,hints:nil) else { throw CaptureFailure.pngEncoding }
                try charge(cg)
                let id = ObjectIdentifier(picture)
                if pictures[id] == nil { pictures[id] = try CaptureFiles.encodePNG(cg) }
                item["picture"] = pictures[id]
            }
            return item
        }
        let data = try PropertyListSerialization.data(fromPropertyList:["version":1,"image":CaptureFiles.encodePNG(image),
                                                                    "layers":entries],format:.binary,options:0)
        guard data.count <= PROJECT_BYTES else { throw CaptureFailure.pngEncoding }
        return data
    }

    static func decode(_ data:Data) throws -> (CGImage,[Mark]) {
        let invalid = CocoaError(.fileReadCorruptFile)
        guard data.count <= PROJECT_BYTES,
              let root = try PropertyListSerialization.propertyList(from:data,format:nil) as? [String:Any],
              root["version"] as? Int == 1, let original = root["image"] as? Data,
              let items = root["layers"] as? [[String:Any]], items.count <= MAX_MARKS else { throw invalid }
        var budget = PROJECT_PIXELS
        func inspect(_ data:Data) throws -> CGImageSource {
            guard let src = CGImageSourceCreateWithData(data as CFData,nil),
                  CGImageSourceGetType(src) as String? == "public.png",
                  let props = CGImageSourceCopyPropertiesAtIndex(src,0,nil) as? [CFString:Any],
                  let w = props[kCGImagePropertyPixelWidth] as? Int, let h = props[kCGImagePropertyPixelHeight] as? Int,
                  (1...32768).contains(w),(1...32768).contains(h), w*h <= budget else { throw invalid }
            budget -= w*h
            return src
        }
        let source = try inspect(original)
        var pictures = [Int:CGImageSource]()
        for (index,item) in items.enumerated() where item["picture"] != nil {
            guard let png = item["picture"] as? Data else { throw invalid }
            pictures[index] = try inspect(png)
        }
        guard let base = CGImageSourceCreateImageAtIndex(source,0,nil) else { throw invalid }
        func point(_ pair:[Double]) throws -> CGPoint {
            guard pair.count == 2, pair.allSatisfy({ abs($0) <= 65536 }) else { throw invalid }
            return CGPoint(x:pair[0],y:pair[1])
        }
        var marks = [Mark]()
        marks.reserveCapacity(items.count)
        for item in items {
            guard let tool = Tool(rawValue:item["tool"] as? String ?? ""),tool != .select,
                  let list = item["points"] as? [[Double]],(2...MARK_PATH).contains(list.count),
                  let style = item["style"] as? [String:Any], let text = item["text"] as? String,text.utf16.count < MARK_TEXT,
                  let ink = NSColor.markColor(item["ink"] as? String ?? ""),
                  let width = item["width"] as? Double,(0...4096).contains(width),
                  let rotation = item["rotation"] as? Double,abs(rotation) <= 100 else { throw invalid }
            var mark = Mark(tool:tool,points:try list.map(point),color:ink,width:width,text:text)
            mark.style.load(style,for:tool)
            mark.rotation = rotation
            mark.locked = tool.isLayer && item["locked"] as? Bool == true
            if let pair = item["source"] as? [Double] { mark.source = try point(pair) }
            if let src = pictures[marks.count] {
                guard let image = CGImageSourceCreateImageAtIndex(src,0,nil) else { throw invalid }
                mark.picture = NSImage(cgImage:image,size:.zero)
            }
            if tool.crops && (marks.contains { $0.tool.crops } || mark.rect.isEmpty ||
                !CGRect(x:0,y:0,width:base.width,height:base.height).intersects(mark.rect)) { throw invalid }
            if ![.line,.arrow,.freehand].contains(tool), (mark.rect.isEmpty || mark.rect.width*mark.rect.height > CGFloat(PROJECT_PIXELS)) {
                throw invalid
            }
            marks.append(mark)
        }
        return (base,marks)
    }
}
