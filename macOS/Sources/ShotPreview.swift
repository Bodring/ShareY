import SwiftUI
import UniformTypeIdentifiers

struct PreviewSettings: View {
    @AppStorage("ShowPreview") private var show = false
    @AppStorage("PreviewCorner") private var corner = 0
    @AppStorage("PreviewWidth") private var width = 300
    @AppStorage("PreviewSeconds") private var seconds = 5

    var body: some View {
        Section("Быстрые действия") {
            Toggle("Показывать миниатюру снимка",isOn:$show)
            if show {
                Picker("Расположение",selection:$corner) {
                    Text("Справа внизу").tag(0)
                    Text("Слева внизу").tag(1)
                    Text("Справа вверху").tag(2)
                    Text("Слева вверху").tag(3)
                }
                Stepper("\(uiString("Ширина")) — \(width) \(uiString("пт"))",value:$width,in:280...480,step:20)
                Stepper("\(uiString("Скрывать через")) \(seconds) \(uiString("с"))",value:$seconds,in:2...30)
                Text("Перетащите изображение в другое приложение или закрепите поверх окон.").foregroundStyle(.secondary)
            }
        }
    }
}

@MainActor
final class ShotPreview: NSPanel {
    enum Action { case copy, save, edit, text, trash, pin, close }
    var onDismiss:(()->Void)?
    private var timer:Task<Void,Never>?
    private var pinned = false
    private var over = false
    private var seconds = 5

    init(image:CGImage, file:URL?, pinned:Bool = false, action:@escaping (Action)->Void) {
        let defaults = UserDefaults.standard
        let width = min(480,max(280,defaults.object(forKey:"PreviewWidth") as? Int ?? 300))
        let corner = defaults.integer(forKey:"PreviewCorner")
        let screen = ScreenCapture.display(under:NSEvent.mouseLocation)?.visibleFrame ?? .zero
        let ratio = CGFloat(image.height)/CGFloat(image.width)
        let h = min(280,max(90,CGFloat(width)*ratio))+56
        let rect = CGRect(x:corner%2 == 0 ? screen.maxX-CGFloat(width)-16 : screen.minX+16,
                          y:corner < 2 ? screen.minY+16 : screen.maxY-h-16,width:CGFloat(width),height:h)
        super.init(contentRect:rect,styleMask:[.borderless,.nonactivatingPanel,.resizable],backing:.buffered,defer:false)
        self.pinned = pinned
        seconds = min(30,max(2,defaults.object(forKey:"PreviewSeconds") as? Int ?? 5))
        minSize = CGSize(width:280,height:126)
        level = .floating
        isMovableByWindowBackground = true
        isReleasedWhenClosed = false
        isOpaque = false
        backgroundColor = .clear
        hasShadow = true
        hidesOnDeactivate = false
        collectionBehavior = [.canJoinAllSpaces,.fullScreenAuxiliary]
        contentView = NSHostingView(rootView:ShotCard(image:image,canTrash:file != nil,pinned:pinned,
            hover:{ [weak self] value in self?.over = value; self?.schedule() },
            perform:{ [weak self] command in
                guard let self else { return }
                if command == .pin { self.pinned.toggle(); self.schedule(); return }
                self.close()
                action(command)
            }))
        schedule()
    }

    private func schedule() {
        timer?.cancel()
        guard !pinned, !over else { return }
        let delay = seconds
        timer = Task { [weak self] in
            do { try await Task.sleep(for:.seconds(delay)) } catch { return }
            self?.close()
        }
    }

    func dismissTransient() { if !pinned { close() } }
    override func close() {
        timer?.cancel()
        contentView = nil
        super.close()
        onDismiss?()
        onDismiss = nil
    }
}

private struct ShotCard: View {
    let image:CGImage
    let canTrash:Bool
    @State var pinned:Bool
    let hover:(Bool)->Void
    let perform:(ShotPreview.Action)->Void

    private func icon(_ name:String,_ title:String,_ action:ShotPreview.Action) -> some View {
        Button {
            if action == .pin { pinned.toggle() }
            perform(action)
        } label: { Image(systemName:name).frame(width:23,height:24) }.help(uiString(title)).accessibilityLabel(uiString(title))
    }

    var body: some View {
        VStack(spacing:6) {
            Image(decorative:image,scale:1).resizable().scaledToFit().frame(maxWidth:.infinity,maxHeight:.infinity)
                .onDrag {
                    let provider = NSItemProvider()
                    provider.suggestedName = "ShareY.png"
                    let cg = image
                    provider.registerDataRepresentation(forTypeIdentifier:UTType.png.identifier,visibility:.all) { reply in
                        do { reply(try CaptureFiles.encodePNG(cg),nil) } catch { reply(nil,error) }
                        return nil
                    }
                    return provider
                }
            HStack(spacing:8) {
                icon("doc.on.doc","Скопировать",.copy)
                icon("square.and.arrow.down","Сохранить как…",.save)
                icon("pencil","Разметка",.edit)
                icon("text.viewfinder","Скопировать текст",.text)
                icon(pinned ? "pin.fill" : "pin",pinned ? "Открепить" : "Закрепить поверх окон",.pin)
                if canTrash { icon("trash","Переместить файл в Корзину…",.trash) }
                Spacer(minLength:0)
                icon("xmark","Закрыть",.close)
            }.buttonStyle(.borderless)
        }.padding(10).background(.regularMaterial,in:RoundedRectangle(cornerRadius:15))
            .onHover(perform:hover)
    }
}
