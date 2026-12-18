import AppKit
import SwiftUI

@MainActor
enum OcrClipboard {
    static func write(_ text: String, expected: Int? = nil, to board: NSPasteboard = .general) throws {
        guard !text.isEmpty else { throw CaptureFailure.noText }
        if let expected, board.changeCount != expected { throw CaptureFailure.clipboardChanged }
        board.clearContents()
        guard board.setString(text, forType: .string) else { throw CaptureFailure.clipboardUnavailable }
    }
}

struct OcrPreview: View {
    let file: URL
    @Environment(\.dismiss) private var dismiss
    @State private var languages: [String] = []
    @State private var language = ""
    @State private var resultLanguage: String?
    @State private var text = ""
    @State private var failure: String?
    @State private var copied = false

    var body: some View {
        let current = resultLanguage == language
        VStack(alignment: .leading, spacing: 14) {
            Text(file.lastPathComponent).font(.headline).lineLimit(1).truncationMode(.middle)
            Picker("Язык текста", selection: $language) {
                Text("Автоматически").tag("")
                ForEach(languages, id: \.self) { tag in
                    Text(Locale.current.localizedString(forIdentifier: tag) ?? tag).tag(tag)
                }
            }
            GroupBox {
                ScrollView {
                    if current {
                        Text(text).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading)
                    } else {
                        ProgressView("Распознавание…").padding()
                    }
                }
                .padding(6)
            }
            if let failure { Text(failure).foregroundStyle(.red) }
            HStack {
                Spacer()
                Button("Закрыть") { dismiss() }.keyboardShortcut(.cancelAction)
                Button(copied ? "Скопировано" : "Копировать текст") {
                    do {
                        try OcrClipboard.write(text)
                        copied = true
                        failure = nil
                    } catch { failure = error.localizedDescription }
                }
                .disabled(!current || text.isEmpty)
                .keyboardShortcut(.defaultAction)
            }
        }
        .padding(20)
        .frame(minWidth: 450, idealWidth: 580, minHeight: 320, idealHeight: 420)
        .task(id: language) {
            let choice = language
            let url = file
            resultLanguage = nil
            text = ""
            failure = nil
            copied = false
            if languages.isEmpty {
                let supported = await Task.detached { try? CaptureFiles.recognitionLanguages() }.value
                guard !Task.isCancelled else { return }
                languages = supported ?? []
            }
            do {
                let result = try await Task.detached(priority: .userInitiated) {
                    try CaptureFiles.recognizeText(in: url, language: choice.isEmpty ? nil : choice)
                }.value
                guard !Task.isCancelled, language == choice else { return }
                text = result
            } catch {
                guard !Task.isCancelled, language == choice else { return }
                failure = error.localizedDescription
            }
            resultLanguage = choice
        }
    }
}
