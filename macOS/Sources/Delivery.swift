import Foundation
import Security
import SwiftUI

struct Destination: Codable, Sendable, Equatable {
    enum Kind: String, Codable, CaseIterable {
        case folder = "Папка, NAS или облачный диск"
        case dav = "WebDAV"
        case yandex = "Яндекс Диск"
        case mail = "Облако Mail"
        case post = "HTTPS · POST"
    }
    var id = UUID()
    var kind: Kind = .folder
    var address = ""
    var user = ""
    var onlyRemote = false

    var endpoint: URL? {
        if kind == .folder {
            guard address.hasPrefix("/"), !address.contains("\0") else { return nil }
            return URL(fileURLWithPath: address, isDirectory: true)
        }
        guard let url = URL(string: address), url.scheme?.lowercased() == "https",
              let host = url.host, !host.isEmpty, url.user == nil, url.password == nil,
              url.query == nil, url.fragment == nil else { return nil }
        if kind == .yandex && (host != "webdav.yandex.ru" || (url.port ?? 443) != 443) { return nil }
        if kind == .mail && (host != "webdav.cloud.mail.ru" || (url.port ?? 443) != 443) { return nil }
        return url
    }

    static var current: Destination? {
        guard let data = UserDefaults.standard.data(forKey: "Destination") else { return nil }
        return try? JSONDecoder().decode(Self.self, from: data)
    }

    private var query: [String: Any] {
        [kSecClass as String: kSecClassGenericPassword, kSecAttrService as String: "com.bodring.sharey.mac.delivery",
         kSecAttrAccount as String: id.uuidString]
    }

    func enable(secret: String) throws {
        let data = try JSONEncoder().encode(self)
        guard endpoint != nil, kind == .folder || kind == .post ||
                (!user.isEmpty && !user.contains(":") && !secret.isEmpty) else { throw URLError(.badURL) }
        let previous = Self.current
        if kind != .folder && !secret.isEmpty {
            var item = query
            item[kSecValueData as String] = Data(secret.utf8)
            let result = SecItemAdd(item as CFDictionary, nil)
            guard result == errSecSuccess else { throw NSError(domain: NSOSStatusErrorDomain, code: Int(result)) }
        }
        UserDefaults.standard.set(data, forKey: "Destination")
        previous?.forgetSecret()
    }

    func forgetSecret() {
        if kind != .folder { SecItemDelete(query as CFDictionary) }
    }

    func secret() throws -> String {
        var item = query
        item[kSecReturnData as String] = true
        var result: CFTypeRef?
        let status = SecItemCopyMatching(item as CFDictionary, &result)
        if status == errSecItemNotFound && kind == .post { return "" }
        guard status == errSecSuccess, let data = result as? Data, let text = String(data: data, encoding: .utf8) else {
            throw NSError(domain: NSOSStatusErrorDomain, code: Int(status))
        }
        return text
    }
}

private final class DirectTransfer: NSObject, URLSessionTaskDelegate {
    func urlSession(_ session: URLSession, task: URLSessionTask, willPerformHTTPRedirection response: HTTPURLResponse,
                    newRequest request: URLRequest, completionHandler: @escaping @Sendable (URLRequest?) -> Void) {
        completionHandler(nil)
    }
}

actor Delivery {
    static let shared = Delivery()
    static let queue = URL.applicationSupportDirectory.appending(path: "ShareY/uploads", directoryHint: .isDirectory)
    private var active = Set<UUID>()

    static func pending(_ target: Destination) -> URL {
        queue.appending(path: target.id.uuidString, directoryHint: .isDirectory)
    }

    static func stage(_ file: URL, for target: Destination) throws {
        let folder = pending(target)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let name = UUID().uuidString + "." + file.pathExtension
        let temporary = folder.appending(path: "." + name)
        defer { try? FileManager.default.removeItem(at: temporary) }
        try FileManager.default.copyItem(at: file, to: temporary)
        try FileManager.default.moveItem(at: temporary, to: folder.appending(path: name))
    }

    func retry() async {
        guard let target = Destination.current, active.insert(target.id).inserted else { return }
        defer { active.remove(target.id) }
        let folder = Self.pending(target)
        guard FileManager.default.fileExists(atPath: folder.path) else { return }
        // The browser extension may launch a second process while the tray is running.
        let lock = open(folder.appending(path: ".lock").path, O_CREAT | O_RDWR | O_NOFOLLOW, 0o600)
        guard lock >= 0 else { return }
        defer { close(lock) }
        guard flock(lock, LOCK_EX | LOCK_NB) == 0 else { return }
        do {
            while Destination.current == target {
                let files = try FileManager.default.contentsOfDirectory(at:folder,includingPropertiesForKeys:[],
                    options:[.skipsHiddenFiles]).filter {
                    ["jpg","png"].contains($0.pathExtension) && UUID(uuidString:$0.deletingPathExtension().lastPathComponent) != nil
                }
                guard !files.isEmpty else { break }
                for entry in files {
                    guard Destination.current == target, !Task.isCancelled else { return }
                    // Recheck the file after previous awaits, without cached directory metadata.
                    let file = folder.appending(path:entry.lastPathComponent)
                    let properties = try file.resourceValues(forKeys:[.isRegularFileKey,.isSymbolicLinkKey])
                    guard properties.isRegularFile == true, properties.isSymbolicLink != true else { throw CocoaError(.fileReadInvalidFileName) }
                    try await deliver(file, to:target)
                    try FileManager.default.removeItem(at:file)
                    UserDefaults.standard.set("Последний файл отправлен",forKey:"DeliveryStatus")
                }
            }
        } catch {
            UserDefaults.standard.set("\(uiString("Ошибка отправки. Файл в очереди.")) \(error.localizedDescription)", forKey: "DeliveryStatus")
        }
    }

    static func publish(_ file: URL, in folder: URL) throws {
        let fm = FileManager.default
        let output = folder.appending(path: file.lastPathComponent)
        guard folder.resolvingSymlinksInPath().standardizedFileURL.path !=
                file.deletingLastPathComponent().resolvingSymlinksInPath().standardizedFileURL.path else {
            throw CocoaError(.fileWriteInvalidFileName)
        }
        if fm.fileExists(atPath: output.path) {
            let info = try output.resourceValues(forKeys: [.isRegularFileKey, .isSymbolicLinkKey])
            guard info.isRegularFile == true, info.isSymbolicLink != true,
                  fm.contentsEqual(atPath: file.path, andPath: output.path) else { throw CocoaError(.fileWriteFileExists) }
            return
        }
        let staging = folder.appending(path: ".sharey-" + UUID().uuidString + ".tmp")
        try fm.copyItem(at: file, to: staging)
        defer { try? fm.removeItem(at: staging) }
        try fm.moveItem(at: staging, to: output)
    }

    private func deliver(_ file: URL, to target: Destination) async throws {
        guard let address = target.endpoint else { throw URLError(.badURL) }
        if target.kind == .folder {
            try Self.publish(file, in: address)
            return
        }
        let post = target.kind == .post
        let secret = try target.secret()
        let mime = file.pathExtension == "png" ? "image/png" : "image/jpeg"
        var request = URLRequest(url: post ? address : address.appending(path: file.lastPathComponent))
        request.timeoutInterval = 60
        request.httpMethod = post ? "POST" : "PUT"
        if post {
            request.setValue(file.deletingPathExtension().lastPathComponent, forHTTPHeaderField: "Idempotency-Key")
            let boundary = UUID().uuidString
            request.setValue("multipart/form-data; boundary=\(boundary)", forHTTPHeaderField: "Content-Type")
            if !secret.isEmpty { request.setValue("Bearer " + secret, forHTTPHeaderField: "Authorization") }
            var body = Data("--\(boundary)\r\nContent-Disposition: form-data; name=\"file\"; filename=\"\(file.lastPathComponent)\"\r\nContent-Type: \(mime)\r\n\r\n".utf8)
            let tail = Data("\r\n--\(boundary)--\r\n".utf8)
            let input = try FileHandle(forReadingFrom:file)
            defer { try? input.close() }
            if let size = try file.resourceValues(forKeys:[.fileSizeKey]).fileSize, size <= 256 * 1024 * 1024 {
                body.reserveCapacity(body.count + size + tail.count)
            }
            while let chunk = try autoreleasepool(invoking:{ try input.read(upToCount:256 * 1024) }), !chunk.isEmpty {
                body.append(chunk)
            }
            body.append(tail)
            request.httpBody = body
        } else {
            let token = Data("\(target.user):\(secret)".utf8).base64EncodedString()
            request.setValue("Basic " + token, forHTTPHeaderField: "Authorization")
            request.setValue(mime, forHTTPHeaderField: "Content-Type")
            request.httpBody = try Data(contentsOf: file, options: .mappedIfSafe)
        }
        let configuration = URLSessionConfiguration.ephemeral
        configuration.urlCredentialStorage = nil
        configuration.httpShouldSetCookies = false
        let session = URLSession(configuration: configuration, delegate: DirectTransfer(), delegateQueue: nil)
        defer { session.invalidateAndCancel() }
        let (_, response) = try await session.bytes(for: request)
        guard let http = response as? HTTPURLResponse, [200, 201, 204].contains(http.statusCode),
              http.mimeType != "text/html" else { throw URLError(.badServerResponse) }
    }
}

struct DeliverySettings: View {
    @State private var current = Destination.current
    @State private var draft = Destination()
    @State private var secret = ""
    @State private var confirming = false
    @AppStorage("DeliveryStatus") private var status = ""

    var body: some View {
        Section("Облако и сервер") {
            if let current {
                Text("\(uiString("Автоотправка")) · \(current.address)").textSelection(.enabled)
                Text(uiString(current.onlyRemote ? "После отправки снимок удаляется из очереди" : "Сохраняется локальная копия"))
                HStack {
                    Button("Повторить") { Task { await Delivery.shared.retry() } }
                    Button("Отключить и забыть") {
                        UserDefaults.standard.removeObject(forKey: "Destination")
                        current.forgetSecret()
                        self.current = nil
                        status = ""
                    }
                }
            } else {
                Picker("Назначение", selection: $draft.kind) {
                    ForEach(Destination.Kind.allCases, id: \.self) { kind in Text(uiString(kind.rawValue)).tag(kind) }
                }.onChange(of: draft.kind) {
                    secret = ""
                    draft.user = ""
                    switch draft.kind {
                    case .yandex: draft.address = "https://webdav.yandex.ru/"
                    case .mail: draft.address = "https://webdav.cloud.mail.ru/"
                    default: draft.address = ""
                    }
                }
                if draft.kind == .folder {
                    HStack {
                        Text(draft.address.isEmpty ? uiString("Папка не выбрана") : draft.address).lineLimit(1).truncationMode(.middle)
                        Button("Выбрать…") {
                            let panel = NSOpenPanel()
                            panel.canChooseFiles = false
                            panel.canChooseDirectories = true
                            if panel.runModal() == .OK, let url = panel.url { draft.address = url.path }
                        }
                    }
                } else {
                    TextField("HTTPS-адрес", text: $draft.address)
                    if draft.kind != .post { TextField("Логин", text: $draft.user) }
                    SecureField(uiString(draft.kind == .post ? "Токен Bearer (необязательно)" : "Пароль приложения"), text: $secret)
                }
                Toggle("Хранить только в месте назначения", isOn: $draft.onlyRemote)
                Button("Включить автоотправку…") { confirming = true }.disabled(draft.endpoint == nil)
            }
            if !status.isEmpty { Text(uiString(status)).textSelection(.enabled) }
            Button("Открыть очередь") {
                do {
                    try FileManager.default.createDirectory(at: Delivery.queue, withIntermediateDirectories: true)
                    NSWorkspace.shared.open(Delivery.queue)
                } catch { status = error.localizedDescription }
            }
        }
        .alert("Отправлять все новые сохраняемые снимки PNG и JPEG?", isPresented: $confirming) {
            Button("Включить") {
                do {
                    draft.id = UUID()
                    try draft.enable(secret: secret)
                    current = draft
                    secret = ""
                    status = ""
                } catch { status = error.localizedDescription }
            }
            Button("Отмена", role: .cancel) {}
        } message: { Text(draft.address) }
    }
}
