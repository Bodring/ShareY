import AppKit
import ScreenCaptureKit

enum CaptureFailure: LocalizedError {
    case displayUnavailable
    case frameTooLarge
    case windowUnavailable
    case clipboardUnavailable
    case pngEncoding
    case clipboardChanged
    case ocrLanguage
    case noText

    var errorDescription: String? {
        switch self {
        case .frameTooLarge: "Слишком большой кадр. Выберите меньшую область."
        case .displayUnavailable: "Не удалось найти выбранный дисплей."
        case .windowUnavailable: "У активного приложения нет доступного для захвата окна."
        case .clipboardUnavailable: "Не удалось записать результат в буфер обмена."
        case .pngEncoding: "Не удалось преобразовать снимок в PNG."
        case .clipboardChanged: "Буфер обмена изменился. Повторите копирование."
        case .ocrLanguage: "Выбранный язык распознавания недоступен."
        case .noText: "Текст не найден. Попробуйте другой язык."
        }
    }
}

enum ScreenCapture {
    static func display(under point: CGPoint) -> NSScreen? {
        NSScreen.screens.first { $0.frame.contains(point) } ?? NSScreen.main
    }

    static func displayID(for screen: NSScreen) -> CGDirectDisplayID? {
        (screen.deviceDescription[NSDeviceDescriptionKey("NSScreenNumber")] as? NSNumber)?.uint32Value
    }

    static func displayFilter(for id: CGDirectDisplayID) async throws -> SCContentFilter {
        let content = try await SCShareableContent.excludingDesktopWindows(false, onScreenWindowsOnly: true)
        guard let display = content.displays.first(where: { $0.displayID == id }) else {
            throw CaptureFailure.displayUnavailable
        }
        let ownPID = ProcessInfo.processInfo.processIdentifier
        return SCContentFilter(
            display: display,
            excludingApplications: content.applications.filter {
                $0.processID == ownPID || (UserDefaults.standard.bool(forKey:"ExcludeNotifications") &&
                    $0.bundleIdentifier.lowercased() == "com.apple.notificationcenterui")
            },
            exceptingWindows: []
        )
    }

    static func activeWindow(for pid: pid_t?) async throws -> SCWindow {
        guard let pid else { throw CaptureFailure.windowUnavailable }
        let content = try await SCShareableContent.excludingDesktopWindows(true, onScreenWindowsOnly: true)
        let orderedWindows = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements],
                                                       kCGNullWindowID) as? [[String: Any]] ?? []
        let visibleIDs = Set(content.windows.filter { $0.isOnScreen && $0.windowLayer == 0 }.map(\.windowID))
        let windowID = orderedWindows.lazy
            .filter { ($0[kCGWindowOwnerPID as String] as? NSNumber)?.int32Value == pid }
            .compactMap { ($0[kCGWindowNumber as String] as? NSNumber)?.uint32Value }
            .first(where: { visibleIDs.contains($0) })
        guard let windowID, let window = content.windows.first(where: { $0.windowID == windowID }) else {
            throw CaptureFailure.windowUnavailable
        }
        return window
    }

    static func screenshot(filter: SCContentFilter, region: CGRect? = nil, preferences: Preferences,
                           nativeOnly: Bool = false, isolation: isolated (any Actor)? = #isolation) async throws -> CGImage {
        let hdr = UserDefaults.standard.bool(forKey:"CaptureHDR")
        let configuration = configuration(for:filter,region:region,hdr:hdr)
        // Prefer the best supplied surface. Do not request a fictitious
        // higher-DPI canvas by multiplying the capture dimensions.
        configuration.captureResolution = .best
        if nativeOnly { configuration.scalesToFit = false }
        guard let width = Int32(exactly: configuration.width),
              let height = Int32(exactly: configuration.height),
              syScreenSurfaceBytes(width, height, hdr ? 8 : 4) != 0 else { throw CaptureFailure.frameTooLarge }
        configuration.showsCursor = preferences[CURSOR] != 0
        configuration.ignoreShadowsSingleWindow = preferences[SHADOW] == 0
        return try await SCScreenshotManager.captureImage(contentFilter: filter, configuration: configuration)
    }

    static func configuration(for filter: SCContentFilter, region: CGRect?, hdr:Bool = false) -> SCStreamConfiguration {
        let configuration:SCStreamConfiguration
        #if arch(arm64)
        configuration = hdr ? SCStreamConfiguration(preset:.captureHDRScreenshotCanonicalDisplay) : SCStreamConfiguration()
        #else
        configuration = SCStreamConfiguration()
        #endif
        if let region { configuration.sourceRect = region }
        let pixels = CaptureGeometry.pixelSize(
            for: region?.size ?? filter.contentRect.size,
            scale: CGFloat(filter.pointPixelScale)
        )
        configuration.width = Int(pixels.width)
        configuration.height = Int(pixels.height)
        return configuration
    }
}
