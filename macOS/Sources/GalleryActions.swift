import AppKit
import ImageIO
import UniformTypeIdentifiers

// Only images explicitly written by this installation can ever expire. Never
// infer ownership from a filename, an imported folder or a gallery search.
actor CaptureLedger {
    static let shared = CaptureLedger()
    struct Item: Codable, Sendable {
        let application:String
        let created:Date
        let modified:Date
        let inode:UInt64
        let volume:UInt64
        let bytes:UInt64
        let eligible:Bool

        init?(_ url:URL, application:String, eligible:Bool) {
            guard let a = try? FileManager.default.attributesOfItem(atPath:url.path),
                  a[.type] as? FileAttributeType == .typeRegular,
                  let creation = a[.creationDate] as? Date, let modification = a[.modificationDate] as? Date,
                  let id = a[.systemFileNumber] as? NSNumber,let fs = a[.systemNumber] as? NSNumber,
                  let size = a[.size] as? NSNumber else { return nil }
            self.application = application
            self.eligible = eligible
            created = creation
            modified = modification
            inode = id.uint64Value
            volume = fs.uint64Value
            bytes = size.uint64Value
        }
        func matches(_ url:URL) -> Bool {
            guard let now = Item(url,application:"",eligible:false) else { return false }
            return now.inode == inode && now.volume == volume && now.bytes == bytes &&
                now.created == created && now.modified == modified
        }
    }
    private let key = "CaptureLedger.v1"
    private func load() -> [String:Item] {
        guard let data = UserDefaults.standard.data(forKey:key) else { return [:] }
        return (try? PropertyListDecoder().decode([String:Item].self,from:data)) ?? [:]
    }
    private func save(_ entries:[String:Item]) {
        if let data = try? PropertyListEncoder().encode(entries) { UserDefaults.standard.set(data,forKey:key) }
    }
    func applications() -> [String:String] { load().mapValues(\.application) }

    func note(_ file:URL,application:String?) {
        guard Preferences()[HISTORY_ON] == 1,
              let item = Item(file,application:application ?? "",eligible:UserDefaults.standard.integer(forKey:"ExpireDays") > 0) else { return }
        var entries = load()
        entries[file.path] = item
        if entries.count > 2048, let oldest = entries.min(by: { $0.value.created < $1.value.created }) {
            entries.removeValue(forKey:oldest.key)
        }
        save(entries)
    }

    func clean() {
        let defaults = UserDefaults.standard
        let days = defaults.integer(forKey:"ExpireDays")
        guard [7,30,90].contains(days), Preferences()[HISTORY_ON] == 1 else { return }
        let cutoff = Date().addingTimeInterval(-Double(days)*86400)
        let favorites = Set(defaults.stringArray(forKey:"Favorites") ?? [])
        let root = CaptureFiles.directory.resolvingSymlinksInPath().standardizedFileURL.path + "/"
        var entries = load()
        for (path,item) in entries where item.eligible && item.created < cutoff && !favorites.contains(path) {
            let file = URL(fileURLWithPath:path)
            guard file.resolvingSymlinksInPath().standardizedFileURL.path.hasPrefix(root),item.matches(file) else { continue }
            do {
                try FileManager.default.trashItem(at:file,resultingItemURL:nil)
                entries.removeValue(forKey:path)
            } catch { continue }
        }
        save(entries)
    }
}

enum GalleryExport {
    static func describe(_ url:URL) -> String {
        let bytes = (try? url.resourceValues(forKeys:[.fileSizeKey]).fileSize) ?? 0
        let size = ByteCountFormatter.string(fromByteCount:Int64(bytes),countStyle:.file)
        guard let source = CGImageSourceCreateWithURL(url as CFURL,nil),
              let info = CGImageSourceCopyPropertiesAtIndex(source,0,nil) as? [CFString:Any],
              let w = info[kCGImagePropertyPixelWidth] as? Int, let h = info[kCGImagePropertyPixelHeight] as? Int else { return size }
        return "\(w) × \(h) · \(size)"
    }

    static func convert(_ files:[URL],folder:URL,limit:Int,jpeg:Bool) async throws {
        for file in files {
            try Task.checkCancellation()
            try autoreleasepool {
                guard let source = CGImageSourceCreateWithURL(file as CFURL,nil),
                      let image = CGImageSourceCreateThumbnailAtIndex(source,0,[
                        kCGImageSourceCreateThumbnailFromImageAlways:true,
                        kCGImageSourceCreateThumbnailWithTransform:true,
                        kCGImageSourceThumbnailMaxPixelSize:limit] as CFDictionary) else { throw CocoaError(.fileReadCorruptFile) }
                let type:UTType = jpeg ? .jpeg : .png
                let suffix = jpeg ? "jpg" : "png"
                let temp = folder.appending(path:".\(UUID())."+suffix)
                defer { try? FileManager.default.removeItem(at:temp) }
                guard let dest = CGImageDestinationCreateWithURL(temp as CFURL,type.identifier as CFString,1,nil) else {
                    throw CocoaError(.fileWriteUnknown)
                }
                CGImageDestinationAddImage(dest,image,[kCGImageDestinationLossyCompressionQuality:0.92] as CFDictionary)
                guard CGImageDestinationFinalize(dest) else { throw CocoaError(.fileWriteUnknown) }
                let name = file.deletingPathExtension().lastPathComponent + "-\(limit)." + suffix
                _ = try CaptureFiles.publish(temp,to:folder.appending(path:name))
            }
        }
    }
}
