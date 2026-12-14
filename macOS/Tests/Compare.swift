import Foundation
import ImageIO
import CoreGraphics

// Standalone CLI, never linked to ShareY. Compare only the synthetic fixtures.
func pixels(_ url:URL) throws -> (Int,Int,[UInt8]) {
    guard let src = CGImageSourceCreateWithURL(url as CFURL,nil),
          let image = CGImageSourceCreateImageAtIndex(src,0,nil),
          let ctx = CGContext(data:nil,width:image.width,height:image.height,bitsPerComponent:8,
                              bytesPerRow:image.width*4,space:CGColorSpaceCreateDeviceRGB(),
                              bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue),let data = ctx.data
    else { throw CocoaError(.fileReadCorruptFile) }
    ctx.draw(image,in:CGRect(x:0,y:0,width:image.width,height:image.height))
    return (image.width,image.height,Array(UnsafeBufferPointer(start:data.assumingMemoryBound(to:UInt8.self),count:image.width*image.height*4)))
}

func compare(_ old:URL,_ new:URL) throws -> Double {
    let a = try pixels(old),b = try pixels(new)
    guard a.0 == b.0,a.1 == b.1 else { return 100 }
    var changed = 0
    for i in stride(from:0,to:a.2.count,by:4) {
        if (0..<4).contains(where:{ abs(Int(a.2[i+$0])-Int(b.2[i+$0])) > 12 }) { changed += 1 }
    }
    return 100*Double(changed)/Double(a.0*a.1)
}

func memory(_ root:URL) throws -> [String:Double] {
    let csv = try String(contentsOf:root.appending(path:"memory.csv"),encoding:.utf8)
    var values = [String:Double]()
    for row in csv.split(whereSeparator:\.isNewline).dropFirst() {
        let fields = row.split(separator:",")
        guard fields.count >= 3,let bytes = Double(fields[2]),bytes > 0 else { throw CocoaError(.fileReadCorruptFile) }
        values[String(fields[0])] = bytes/1048576
    }
    return values
}

guard CommandLine.arguments.count == 3 else { exit(2) }
let base = URL(fileURLWithPath:CommandLine.arguments[1])
let current = URL(fileURLWithPath:CommandLine.arguments[2])
let fm = FileManager.default
let files = try fm.contentsOfDirectory(atPath:base.path).filter {
    $0.hasPrefix("ShareY-preview.png.") && $0.hasSuffix(".png") && !$0.contains(".native.")
}.sorted()
var report = ["fixture,changed_percent"]
var missing = 0, compared = 0, changed = 0
for file in files {
    let next = current.appending(path:file)
    guard fm.fileExists(atPath:next.path) else { missing += 1; continue }
    let fraction = try autoreleasepool { try compare(base.appending(path:file),next) }
    compared += 1
    if fraction > 1 { changed += 1 }
    report.append(file+String(format:",%.4f",fraction))
}
try report.joined(separator:"\n").write(to:current.appending(path:"visual-diff.csv"),atomically:true,encoding:.utf8)
guard compared > 0 else { throw CocoaError(.fileReadNoSuchFile) }
print("Images checked \(compared), visually changed over 1% \(changed), missing \(missing)")
if changed > 0 { print("::warning::Review changed ShareY fixtures in visual-diff.csv") }
if missing > 0 { print("::warning::Missing baseline counterparts — \(missing)") }
let prior = try memory(base)
let latest = try memory(current)
for key in latest.keys.sorted() {
    guard let before = prior[key], let after = latest[key] else { continue }
    print(String(format:"%@  %.2f → %.2f MiB",key,before,after))
    if after > before * 1.10 && after-before > 2 {
        print("::warning::Physical footprint grew in \(key) by more than 10% and 2 MiB.")
    }
}
