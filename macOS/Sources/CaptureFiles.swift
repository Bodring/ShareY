import Foundation
import Darwin
import ImageIO
import CoreImage
import UniformTypeIdentifiers
import Vision

enum CaptureFiles {
    static var directory: URL {
        UserDefaults.standard.url(forKey: "Folder") ??
            URL.picturesDirectory.appending(path: "ShareY", directoryHint: .isDirectory)
    }

    static func makeURL(extension pathExtension: String, in directory: URL = directory,
                        preferences: Preferences = Preferences(), application: String? = nil) throws -> URL {
        let now = Date()
        let formatter = DateFormatter()
        formatter.locale = Locale(identifier: "en_US_POSIX")
        func format(_ pattern: String) -> String {
            formatter.dateFormat = pattern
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
        var number = 1
        while FileManager.default.fileExists(atPath: numbered(requested,number).path) { number += 1 }
        return numbered(requested,number)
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

    static func encodePNG(_ image: CGImage) throws -> Data {
        if image.bitmapInfo.contains(.floatComponents), image.bitsPerComponent >= 16,
           let pq = CGColorSpace(name:CGColorSpace.itur_2100_PQ) {
            let source = CIImage(cgImage:image)
            let context = CIContext(options:[.cacheIntermediates:false])
            guard let encoded = context.createCGImage(source,from:source.extent,format:.RGBA16,colorSpace:pq) else {
                throw CaptureFailure.pngEncoding
            }
            return try encode(encoded,as:.png,options:nil)
        }
        return try encode(image, as: .png, options: nil)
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

    static func scaled(_ image: CGImage, preferences: Preferences, region: Bool) throws -> CGImage {
        let factor = Double(preferences[EXPORT_SCALE]) / 100
        guard factor > 1, region || preferences[SCALE_ALL] == 1 else { return image }
        guard let size = outputSize(CGSize(width: image.width,height: image.height), percent: preferences[EXPORT_SCALE])
        else { throw CocoaError(.fileReadTooLarge) }
        let width = Int(size.width), height = Int(size.height)
        guard let context = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8,
                                      bytesPerRow: 0, space: image.colorSpace ?? CGColorSpaceCreateDeviceRGB(),
                                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else {
            throw CocoaError(.fileReadTooLarge)
        }
        let interpolation: [CGInterpolationQuality] = [.high, .medium, .low, .none]
        context.interpolationQuality = interpolation[preferences[EXPORT_FILTER]]
        context.draw(image, in: CGRect(x: 0, y: 0, width: width, height: height))
        guard let output = context.makeImage() else { throw CaptureFailure.pngEncoding }
        return output
    }

    static func save(_ image: CGImage, png: Data?, preferences: Preferences, in directory: URL = directory,
                     application: String? = nil, pending: Bool = false) throws -> URL {
        let format = preferences[FMT]
        let bytes: Data
        let ext: String
        let source = try png ?? (format == 1 ? Data() : encodePNG(image))
        if syUseJpeg(Int32(format), Int64(source.count), Int32(preferences[THRESHOLD])) != 0 {
            let options = [kCGImageDestinationLossyCompressionQuality: Double(preferences[QUALITY]) / 100]
            bytes = try encode(image, as: .jpeg, options: options as CFDictionary)
            ext = "jpg"
        } else {
            bytes = source
            ext = "png"
        }
        let url: URL
        if pending {
            try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
            url = directory.appending(path: UUID().uuidString + "." + ext)
        } else {
            url = try makeURL(extension: ext, in: directory, preferences: preferences, application: application)
        }
        let temporary = url.deletingLastPathComponent().appending(path: ".\(UUID()).tmp")
        defer { try? FileManager.default.removeItem(at: temporary) }
        try bytes.write(to: temporary, options: .withoutOverwriting)
        return try publish(temporary, to:url)
    }

    static func recognitionLanguages() throws -> [String] {
        let request = VNRecognizeTextRequest()
        request.recognitionLevel = .accurate
        return try request.supportedRecognitionLanguages()
    }

    static func recognizeText(in url: URL, language: String? = nil) throws -> String {
        try recognize(VNImageRequestHandler(url:url), language: language)
    }

    static func recognize(_ handler:VNImageRequestHandler, language: String? = nil) throws -> String {
        let request = VNRecognizeTextRequest()
        request.recognitionLevel = .accurate
        request.automaticallyDetectsLanguage = language == nil
        let available = try request.supportedRecognitionLanguages()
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
