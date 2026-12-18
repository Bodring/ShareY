import Foundation
import Darwin
import ImageIO
import CoreImage
import UniformTypeIdentifiers
import Vision
import Synchronization

enum CaptureFiles {
    // CIContext is thread safe. Reuse its pipeline without retaining HDR frames.
    private static let hdrContext = CIContext(options:[.cacheIntermediates:false])
    private static let formatters = Mutex<[String:DateFormatter]>([:])
    private static let supportedLanguages = Mutex<[String]?>(nil)
    static var directory: URL {
        UserDefaults.standard.url(forKey: "Folder") ??
            URL.picturesDirectory.appending(path: "ShareY", directoryHint: .isDirectory)
    }

    static func makeURL(extension pathExtension: String, in directory: URL = directory,
                        preferences: Preferences = Preferences(), application: String? = nil) throws -> URL {
        let now = Date()
        func format(_ pattern: String) -> String {
            let formatter = formatters.withLock { cache in
                if let formatter = cache[pattern] { return formatter }
                let formatter = DateFormatter()
                formatter.locale = Locale(identifier:"en_US_POSIX")
                formatter.timeZone = .autoupdatingCurrent
                formatter.dateFormat = pattern
                cache[pattern] = formatter
                return formatter
            }
            return formatter.string(from: now)
        }
        let folders = ["yyyy-MM", "yyyy-MM-dd", "yyyy/MM", "yyyy/MM/dd", "yyyy", ""]
        var folder = directory
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let pattern = folders[preferences[file: FP_DIR]]
        if !pattern.isEmpty {
            for segment in format(pattern).split(separator: "/") {
                folder.append(path: String(segment), directoryHint: .isDirectory)
                try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
                if try folder.resourceValues(forKeys: [.isSymbolicLinkKey]).isSymbolicLink == true {
                    throw CocoaError(.fileWriteInvalidFileName)
                }
            }
        }
        var parts: [String] = []
        if preferences[file: FP_APP] == 0, let application {
            // A single grapheme (for example a family emoji) can contain
            // many bytes. Reserve space for date, time, random token, an
            // extension and the collision suffix even on decomposing volumes.
            var prefix = ""
            var remaining = 180
            for character in application {
                if "<>:\"/\\|?*".contains(character) ||
                    character.isNewline || character.unicodeScalars.contains(where: { $0.value < 32 }) {
                    continue
                }
                let part = String(character)
                let bytes = max(part.utf8.count, part.decomposedStringWithCanonicalMapping.utf8.count)
                guard bytes <= remaining, prefix.count < 60 else { break }
                prefix.append(character)
                remaining -= bytes
            }
            let name = prefix.trimmingCharacters(in: CharacterSet(charactersIn: " ."))
            if !name.isEmpty { parts.append(name) }
        }
        let date = ["", "yyyy-MM-dd", "dd.MM.yyyy", "yyyyMMdd"][preferences[file: FP_DATE]]
        let time = ["", "HH-mm-ss", "HH-mm-ss-SSS", "HHmmss"][preferences[file: FP_TIME]]
        if !date.isEmpty { parts.append(format(date)) }
        if !time.isEmpty { parts.append(format(time)) }
        let count = Int(syRandomLength(UInt32(preferences[file: FP_RANDOM])))
        if count > 0 {
            let alphabet = Array("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789")
            parts.append(String((0..<count).map { _ in alphabet.randomElement()! }))
        }
        let name = parts.isEmpty ? "ShareY" : parts.joined(separator: ["_", "-", " ", "."][preferences[file: FP_JOIN]])
        return availableURL(folder.appending(path: name + "." + pathExtension))
    }

    private static func numbered(_ url: URL, _ number: Int) -> URL {
        guard number > 1 else { return url }
        let stem = url.deletingPathExtension().lastPathComponent
        return url.deletingLastPathComponent().appending(path: "\(stem) (\(number)).\(url.pathExtension)")
    }

    static func availableURL(_ requested: URL) -> URL {
        let manager = FileManager.default
        guard manager.fileExists(atPath: requested.path) else { return requested }
        let prefix = requested.deletingPathExtension().path
        let suffix = requested.pathExtension
        var number = 2
        while manager.fileExists(atPath: "\(prefix) (\(number)).\(suffix)") { number += 1 }
        return numbered(requested, number)
    }

    // The name chosen at capture start may be taken by the time encoding
    // finishes. Always return the actual published URL, including its suffix.
    static func publish(_ temporary: URL, to requested: URL) throws -> URL {
        var number = 1
        while true {
            let target = numbered(requested,number)
            // All capture writers stage in the destination directory. Ask the
            // filesystem to reject collisions in the rename itself.
            if renamex_np(temporary.path,target.path,UInt32(RENAME_EXCL)) == 0 { return target }
            let error = errno
            if error == EEXIST { number += 1; continue }
            guard error == ENOTSUP || error == EINVAL else {
                throw POSIXError(POSIXErrorCode(rawValue:error) ?? .EIO)
            }
            // Some network filesystems don't support exclusive rename.
            do {
                try FileManager.default.moveItem(at:temporary, to:target)
                return target
            } catch CocoaError.fileWriteFileExists { number += 1 }
        }
    }

    private static func pngSource(_ image:CGImage) throws -> CGImage {
        if image.bitmapInfo.contains(.floatComponents), image.bitsPerComponent >= 16,
           let pq = CGColorSpace(name:CGColorSpace.itur_2100_PQ) {
            let source = CIImage(cgImage:image)
            guard let encoded = hdrContext.createCGImage(source,from:source.extent,format:.RGBA16,colorSpace:pq) else {
                throw CaptureFailure.pngEncoding
            }
            return encoded
        }
        return image
    }

    static func encodePNG(_ image: CGImage, simpleFilter: Bool = false) throws -> Data {
        if simpleFilter, image.bitsPerComponent == 8, image.width * image.height >= 2_000_000 {
            let options = [kCGImagePropertyPNGDictionary:[kCGImagePropertyPNGCompressionFilter:IMAGEIO_PNG_FILTER_SUB]]
            return try encode(image, as:.png, options:options as CFDictionary)
        }
        return try encode(pngSource(image), as: .png, options: nil)
    }

    private static func encode(_ image: CGImage, as type: UTType, options: CFDictionary?) throws -> Data {
        let data = NSMutableData()
        guard let destination = CGImageDestinationCreateWithData(data, type.identifier as CFString, 1, nil) else {
            throw CaptureFailure.pngEncoding
        }
        CGImageDestinationAddImage(destination, image, options)
        guard CGImageDestinationFinalize(destination) else { throw CaptureFailure.pngEncoding }
        return data as Data
    }

    static func outputSize(_ size: CGSize, percent: Int) -> CGSize? {
        guard let width = Int32(exactly: size.width), let height = Int32(exactly: size.height),
              let scale = Int32(exactly: percent) else { return nil }
        let output = syOutputSize(width, height, scale, 0)
        guard output.width > 0, Int64(output.width) * Int64(output.height) <= 64_000_000 else { return nil }
        return CGSize(width: Int(output.width), height: Int(output.height))
    }

    static func exportSize(_ image: CGImage, preferences: Preferences, region: Bool) -> CGSize? {
        let original = CGSize(width:image.width, height:image.height)
        let percent = preferences[EXPORT_SCALE]
        guard percent > 100, region || preferences[SCALE_ALL] == 1 else { return original }
        return outputSize(original, percent:percent)
    }

    static func interpolation(_ filter:Int) -> CGInterpolationQuality {
        switch filter {
        case 1: .medium
        case 2: .low
        case 3: .none
        default: .high
        }
    }

    static func scaled(_ image: CGImage, preferences: Preferences, region: Bool) throws -> CGImage {
        guard let size = exportSize(image, preferences:preferences, region:region)
        else { throw CocoaError(.fileReadTooLarge) }
        let width = Int(size.width), height = Int(size.height)
        if width == image.width && height == image.height { return image }
        guard let context = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8,
                                      bytesPerRow: 0, space: image.colorSpace ?? CGColorSpaceCreateDeviceRGB(),
                                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else {
            throw CocoaError(.fileReadTooLarge)
        }
        context.interpolationQuality = interpolation(preferences[EXPORT_FILTER])
        context.draw(image, in: CGRect(x: 0, y: 0, width: width, height: height))
        guard let output = context.makeImage() else { throw CaptureFailure.pngEncoding }
        return output
    }

    // Keep either the existing PNG or the pixels for the encoder, never both
    // in a queued file job. Defer an unknown automatic format to the worker.
    enum Payload: Sendable {
        case encoded(Data), png(CGImage), jpeg(CGImage), automatic(CGImage)

        init(_ image:CGImage, png:Data?, preferences:Preferences) {
            let format = preferences[FMT]
            if let png {
                self = syUseJpeg(Int32(format),Int64(png.count),Int32(preferences[THRESHOLD])) != 0
                    ? .jpeg(image) : .encoded(png)
            } else { self = format == 1 ? .jpeg(image) : format == 0 ? .png(image) : .automatic(image) }
        }
    }

    static func save(_ image:CGImage, png:Data?, preferences:Preferences, in directory:URL = directory,
                     application:String? = nil, pending:Bool = false) throws -> URL {
        try save(Payload(image,png:png,preferences:preferences),preferences:preferences,
                 in:directory,application:application,pending:pending)
    }

    static func save(_ payload:Payload, preferences:Preferences, in directory:URL,
                     application:String? = nil, pending:Bool = false) throws -> URL {
        if case .automatic(let image) = payload {
            let resolved = try autoreleasepool {
                Payload(image,png:try encodePNG(image),preferences:preferences)
            }
            return try save(resolved,preferences:preferences,in:directory,application:application,pending:pending)
        }
        let ext = if case .jpeg = payload { "jpg" } else { "png" }
        let url: URL
        if pending {
            try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
            url = directory.appending(path: UUID().uuidString + "." + ext)
        } else {
            url = try makeURL(extension: ext, in: directory, preferences: preferences, application: application)
        }
        let temporary = url.deletingLastPathComponent().appending(path: ".\(UUID()).tmp")
        defer { try? FileManager.default.removeItem(at: temporary) }
        func write(_ image:CGImage, type:UTType, options:CFDictionary?) throws {
            guard let destination = CGImageDestinationCreateWithURL(temporary as CFURL,type.identifier as CFString,1,nil)
            else { throw CocoaError(.fileWriteUnknown) }
            CGImageDestinationAddImage(destination,image,options)
            guard CGImageDestinationFinalize(destination) else { throw CocoaError(.fileWriteUnknown) }
        }
        switch payload {
        case .encoded(let bytes): try bytes.write(to:temporary, options:.withoutOverwriting)
        case .jpeg(let image):
            let options = [kCGImageDestinationLossyCompressionQuality: Double(preferences[QUALITY])/100]
            try write(image,type:.jpeg,options:options as CFDictionary)
        case .png(let image): try write(pngSource(image),type:.png,options:nil)
        case .automatic: throw CocoaError(.fileWriteUnknown)
        }
        return try publish(temporary, to:url)
    }

    static func recognitionLanguages() throws -> [String] {
        try supportedLanguages.withLock { cached in
            if let cached { return cached }
            let request = VNRecognizeTextRequest()
            request.recognitionLevel = .accurate
            let languages = try request.supportedRecognitionLanguages()
            if !languages.isEmpty { cached = languages }
            return languages
        }
    }

    static func recognizeText(in url: URL, language: String? = nil) throws -> String {
        try recognize(VNImageRequestHandler(url:url), language: language)
    }

    static func recognize(_ handler:VNImageRequestHandler, language: String? = nil) throws -> String {
        let request = VNRecognizeTextRequest()
        request.recognitionLevel = .accurate
        request.automaticallyDetectsLanguage = language == nil
        let available = try recognitionLanguages()
        if let language {
            guard available.contains(language) else { throw CaptureFailure.ocrLanguage }
            request.recognitionLanguages = [language]
        } else {
            let languages = (Locale.preferredLanguages + ["ru-RU", "en-US"])
                .compactMap { preference in
                    available.first { $0 == preference } ??
                        available.first { $0.split(separator: "-").first == preference.split(separator: "-").first }
                }
            var seenLanguages = Set<String>()
            let uniqueLanguages = languages.filter { seenLanguages.insert($0).inserted }
            if !uniqueLanguages.isEmpty { request.recognitionLanguages = uniqueLanguages }
        }

        try handler.perform([request])
        let text = (request.results ?? []).compactMap { $0.topCandidates(1).first?.string }
            .joined(separator: "\n").trimmingCharacters(in: .whitespacesAndNewlines)
        guard !text.isEmpty else { throw CaptureFailure.noText }
        return text
    }
}
