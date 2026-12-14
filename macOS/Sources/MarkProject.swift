import AppKit
import ImageIO

// A versioned, data-only plist. Never unarchive classes or resolve external URLs.
@MainActor
enum MarkProject {
    static func encode(_ image:CGImage,_ marks:[Mark]) throws -> Data {
        let entries = try marks.map { mark in
            var item:[String:Any] = ["tool":mark.tool.rawValue,"text":mark.text,"style":mark.style.fields,
                "width":Double(mark.width),"ink":mark.color.markHex,"rotation":Double(mark.rotation),
                "locked":mark.locked,"points":mark.points.map { [Double($0.x),Double($0.y)] }]
            if let source = mark.source { item["source"] = [Double(source.x),Double(source.y)] }
            if let picture = mark.picture {
                guard let cg = picture.cgImage(forProposedRect:nil,context:nil,hints:nil) else { throw CaptureFailure.pngEncoding }
                item["picture"] = try CaptureFiles.encodePNG(cg)
            }
            return item
        }
        return try PropertyListSerialization.data(fromPropertyList:["version":1,"image":CaptureFiles.encodePNG(image),
                                                                    "layers":entries],format:.binary,options:0)
    }

    static func decode(_ data:Data) throws -> (CGImage,[Mark]) {
        let invalid = CocoaError(.fileReadCorruptFile)
        guard data.count <= 256*1024*1024,
              let root = try PropertyListSerialization.propertyList(from:data,format:nil) as? [String:Any],
              root["version"] as? Int == 1, let original = root["image"] as? Data,
              let items = root["layers"] as? [[String:Any]], items.count <= MAX_MARKS else { throw invalid }
        var budget = 80_000_000
        func png(_ data:Data) throws -> CGImage {
            guard let src = CGImageSourceCreateWithData(data as CFData,nil),
                  CGImageSourceGetType(src) as String? == "public.png",
                  let props = CGImageSourceCopyPropertiesAtIndex(src,0,nil) as? [CFString:Any],
                  let w = props[kCGImagePropertyPixelWidth] as? Int, let h = props[kCGImagePropertyPixelHeight] as? Int,
                  (1...32768).contains(w),(1...32768).contains(h), w*h <= budget,
                  let image = CGImageSourceCreateImageAtIndex(src,0,nil) else { throw invalid }
            budget -= w*h
            return image
        }
        let base = try png(original)
        func point(_ pair:[Double]) throws -> CGPoint {
            guard pair.count == 2, pair.allSatisfy({ abs($0) <= 65536 }) else { throw invalid }
            return CGPoint(x:pair[0],y:pair[1])
        }
        var marks = [Mark]()
        for item in items {
            guard let tool = Tool(rawValue:item["tool"] as? String ?? ""),tool != .select,
                  let list = item["points"] as? [[Double]],(2...MARK_PATH).contains(list.count),
                  let style = item["style"] as? [String:Any], let text = item["text"] as? String,text.utf16.count <= 65536,
                  let ink = NSColor.markColor(item["ink"] as? String ?? ""),
                  let width = item["width"] as? Double,(0...4096).contains(width),
                  let rotation = item["rotation"] as? Double,abs(rotation) <= 100 else { throw invalid }
            var mark = Mark(tool:tool,points:try list.map(point),color:ink,width:width,text:text)
            mark.style.load(style,for:tool)
            mark.rotation = rotation
            mark.locked = tool.isLayer && item["locked"] as? Bool == true
            if let pair = item["source"] as? [Double] { mark.source = try point(pair) }
            if let pic = item["picture"] as? Data { mark.picture = NSImage(cgImage:try png(pic),size:.zero) }
            if tool.crops && (marks.contains { $0.tool.crops } || mark.rect.isEmpty ||
                !CGRect(x:0,y:0,width:base.width,height:base.height).intersects(mark.rect)) { throw invalid }
            if ![.line,.arrow,.freehand].contains(tool), (mark.rect.isEmpty || mark.rect.width*mark.rect.height > 80_000_000) {
                throw invalid
            }
            marks.append(mark)
        }
        return (base,marks)
    }
}
