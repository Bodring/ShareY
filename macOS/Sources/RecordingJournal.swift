import Foundation
import Darwin

// Only track sessions created by ShareY. Never scan a user's capture folder.
// The OS releases the journal lock if the app crashes or is force-quit.
final class RecordingJournal {
    static let directory = URL.applicationSupportDirectory.appending(path:"ShareY/RecordingSessions",directoryHint:.isDirectory)
    private let url: URL
    private let file: FileHandle

    init(id: UUID, destination: URL, in directory: URL = directory) throws {
        try FileManager.default.createDirectory(at:directory, withIntermediateDirectories:true)
        url = directory.appending(path:id.uuidString + ".json")
        let fd = open(url.path, O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW | O_EXLOCK | O_NONBLOCK, 0o600)
        guard fd >= 0 else { throw POSIXError(POSIXErrorCode(rawValue:errno) ?? .EIO) }
        file = FileHandle(fileDescriptor:fd,closeOnDealloc:true)
        do {
            try file.write(contentsOf:JSONEncoder().encode(destination))
            try file.synchronize()
        } catch {
            try? FileManager.default.removeItem(at:url)
            throw error
        }
    }

    func clear() {
        try? FileManager.default.removeItem(at:url)
        try? file.close()
    }

    static func temporary(_ destination: URL, id: UUID) -> URL {
        destination.deletingLastPathComponent().appending(path:".ShareY-\(id.uuidString).mp4")
    }

    static func rescue(_ source: URL, for destination: URL) throws -> URL {
        let recovered = destination.deletingPathExtension().appendingPathExtension("recovered.mp4")
        return try CaptureFiles.publish(source,to:recovered)
    }

    static func recover(in directory: URL = directory) -> [URL] {
        let files = FileManager.default
        guard let entries = try? files.contentsOfDirectory(at:directory,includingPropertiesForKeys:nil) else { return [] }
        var recovered = [URL]()
        for entry in entries where entry.pathExtension == "json" {
            guard let id = UUID(uuidString:entry.deletingPathExtension().lastPathComponent) else { continue }
            let fd = open(entry.path,O_RDONLY | O_NOFOLLOW | O_EXLOCK | O_NONBLOCK)
            guard fd >= 0 else { continue }
            let file = FileHandle(fileDescriptor:fd,closeOnDealloc:true)
            defer { try? file.close() }
            guard let data = try? file.read(upToCount:16384),
                  let target = try? JSONDecoder().decode(URL.self,from:data),
                  target.isFileURL, ["gif","mp4"].contains(target.pathExtension) else { continue }
            let source = temporary(target,id:id)
            do {
                let info = try source.resourceValues(forKeys:[.isSymbolicLinkKey,.isRegularFileKey])
                guard info.isRegularFile == true, info.isSymbolicLink != true else { continue }
                recovered.append(try rescue(source,for:target))
            } catch CocoaError.fileReadNoSuchFile {
                // If an external volume is offline, retry on the next launch.
                guard files.fileExists(atPath:target.deletingLastPathComponent().path) else { continue }
            } catch { continue }
            try? files.removeItem(at:entry)
        }
        return recovered
    }
}
