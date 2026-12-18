// Run with Sources/RetinaScale.swift under the Swift interpreter. No display changes.
import CoreGraphics

func steps(_ w:Int, _ h:Int, backing:CGFloat = 1) -> [CGSize] {
    let size = CGSize(width:w,height:h)
    return RetinaScale.choices(pixels:size,backing:backing).map { RetinaScale.size(size,at:$0) }
}
precondition(steps(1920,1080) == [CGSize(width:1920,height:1080),CGSize(width:2560,height:1440),CGSize(width:3840,height:2160)])
precondition(steps(2560,1440) == [CGSize(width:2560,height:1440),CGSize(width:5120,height:2880)])
precondition(steps(3840,2160).last == CGSize(width:5120,height:2880))
precondition(steps(1440,3440).last == CGSize(width:2143,height:5120))
precondition(steps(5120,1440).count == 1 && steps(6016,3384).count == 1)
precondition(steps(3024,1964,backing:2).count == 1 && steps(2560,1440,backing:2).count == 1)
precondition(RetinaScale.distinct([1,4/3,2],for:CGSize(width:1,height:1)) == [1,2])
precondition(RetinaScale.size(CGSize(width:301,height:203),at:4/3) == CGSize(width:401,height:271))
var count = 0
for w in stride(from:640,through:8100,by:53) {
    for h in stride(from:410,through:4560,by:47) {
        let choices = steps(w,h)
        precondition(choices.first == CGSize(width:w,height:h))
        precondition(choices == steps(h,w).map { CGSize(width:$0.height,height:$0.width) })
        for (a,b) in zip(choices,choices.dropFirst()) {
            precondition(b.width >= a.width && b.height >= a.height && a != b)
            precondition(b.width <= CGFloat(w*2) && b.height <= CGFloat(h*2))
            precondition(max(b.width,b.height) <= 5120 && min(b.width,b.height) <= 2880)
            precondition(abs(b.width/CGFloat(w) - b.height/CGFloat(h)) <= 1/CGFloat(min(w,h)))
        }
        count += 1
    }
}
print("HiDPI scale limits, rotation and aspect ratios passed for \(count) sizes and their transposes.")
