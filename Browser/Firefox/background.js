"use strict";

// This extension starts a single, local render session on an explicit click or
// shortcut. No host permissions, installed content scripts or network requests.
const HOST = "org.sharey.render";
const PNG = "data:image/png;base64,";
const TITLE = "ShareY Render · Alt+Shift+Y";
const PIXELS = 24000000;
const MAX_FRAME = 48 * 1024 * 1024;
const api = browser;
const ru = api.i18n.getUILanguage().startsWith("ru");
const why = {
    page: ru ? "Откройте обычную веб-страницу." : "Open a regular web page.",
    host: ru ? "Нет связи с ShareY. Проверьте установку модуля связи с браузером." :
               "Cannot reach ShareY. Check the native messaging installation.",
    changed: ru ? "Вкладка или область просмотра изменилась. Выделите область заново." :
                  "The tab or viewport changed. Select the area again.",
    zoom: ru ? "Сбросьте увеличение жестом и повторите выделение." :
               "Reset pinch zoom and select the area again.",
    large: ru ? "Уменьшите область или масштаб снимка." :
                "Select a smaller area or choose a lower scale.",
    render: ru ? "Браузер не смог отрисовать область. Попробуйте другую область или масштаб." :
                 "The browser could not render the area. Try a different region or scale.",
    preview: ru ? "ShareY не удалось открыть снимок страницы." : "ShareY could not open the page preview.",
    selection: ru ? "Проверьте размер области или выберите меньший масштаб." :
                    "Check the selected area or choose a lower scale.",
    annotations: ru ? "Разместите эффекты и их образцы внутри выделения." :
                      "Keep effects and their source areas inside the selection.",
    save: ru ? "ShareY не смог сохранить снимок." : "ShareY could not save the image.",
    busy: ru ? "Закройте инструменты разработчика и повторите попытку." :
               "Close Developer Tools and try again."
};
let current = null;

function label(tabId, text, title) {
    // Never forward browser errors, URLs or user paths to the page.
    api.action.setTitle({tabId, title: title ? "ShareY · " + title : TITLE}).catch(() => {});
    api.action.setBadgeBackgroundColor({tabId, color: text === "!" ? "#bd3c36" : "#2563b1"}).catch(() => {});
    api.action.setBadgeText({tabId, text}).catch(() => {});
}
function check(ok, reason) {
    if (!ok) throw new Error(reason);
}
function active(s) {
    check(current === s && !s.finished, "changed");
}
function stop(s, reason) {
    if (current !== s || s.finished) return;
    s.finished = true;
    clearTimeout(s.timer);
    watch(false);
    if (s.port) {
        try { s.port.disconnect(); } catch { /* The native host already exited. */ }
    }
    label(s.id, reason ? "!" : "", reason ? why[reason] || why.render : "");
    Promise.resolve(s.preparing).catch(() => {}).then(() => release(s))
        .finally(() => { if (current === s) current = null; });
}
function reject(s, error) {
    stop(s, Object.hasOwn(why, error?.message) ? error.message : s.reason);
}
function pngData(url) {
    check(typeof url === "string" && url.startsWith(PNG), "render");
    return url.slice(PNG.length);
}
function dimensions(data, cropped = false) {
    // Only decode the header here. A full decoded preview never has to stay
    // resident in the browser while the native selection window is open.
    check(typeof data === "string" && data.length >= 44 && data.startsWith("iVBORw0KGgo"), "render");
    check(data.length + 12 <= MAX_FRAME, "large");
    const header = Uint8Array.from(atob(data.slice(0, 32)), c => c.charCodeAt(0));
    const view = new DataView(header.buffer);
    check(view.getUint32(12) === 0x49484452, "render");
    const width = view.getUint32(16), height = view.getUint32(20);
    check(width > 0 && height > 0, "render");
    check((cropped || width <= 16384 && height <= 16384) && width * height <= (cropped ? PIXELS + 1048576 : PIXELS), "large");
    return {width, height};
}
function validRequest(s, r) {
    check(r && r.type === "render" && s.state === "preview", "render");
    const {x, y, w, h, width, height, percent} = r;
    check([x,y,w,h,width,height,percent].every(Number.isSafeInteger), "render");
    check(percent >= 100 && percent <= 800 && x >= 0 && y >= 0 && w > 0 && h > 0 &&
          x + w <= s.size.width && y + h <= s.size.height &&
          width === Math.round(w * percent / 100) && height === Math.round(h * percent / 100), "render");
    check(width <= 16384 && height <= 16384 && width * height <= PIXELS, "large");
}

// Executed only in the top frame of the tab that the user invoked us on.
// Never read document contents, titles or URLs.
function readSurface() {
    if (!["http:", "https:", "file:"].includes(location.protocol)) return null;
    return {
        dpr: devicePixelRatio, width: innerWidth, height: innerHeight, x: scrollX, y: scrollY,
        page: performance.timeOrigin, pinch: visualViewport?.scale ?? 1
    };
}
async function inspect(s, afterPreview = false) {
    active(s);
    const [tab, zoom, results] = await Promise.all([
        api.tabs.get(s.id), api.tabs.getZoom(s.id),
        api.scripting.executeScript({target: {tabId: s.id}, func: readSurface})
    ]);
    active(s);
    const v = results[0]?.result;
    check(tab.active && tab.windowId === s.windowId, "changed");
    check(v && Object.values(v).every(Number.isFinite) && v.dpr > 0 &&
          Number.isFinite(zoom) && zoom > 0 && v.width > 0 && v.height > 0, "page");
    check(Math.abs(v.pinch - 1) < 0.001, "zoom");
    const now = {...v, zoom, document: results[0].documentId};
    if (s.surface) check(Object.keys(now).every(key =>
        (afterPreview && key === "height") || now[key] === s.surface[key]), "changed");
    return now;
}
async function preview(s, retry = false) {
    s.reason = "page";
    s.surface = await inspect(s);
    const data = pngData(await api.tabs.captureVisibleTab(s.windowId, {format: "png"}));
    const after = await inspect(s, !retry && s.attached);
    if (after.height !== s.surface.height) {
        // The Chromium info bar finished opening between the first layout
        // probe and preview. No selection exists yet. Retry only this case.
        s.surface = after;
        return preview(s, true);
    }
    const {width, height, dpr} = s.surface;
    s.size = dimensions(data);
    check(Math.abs(s.size.width - width * dpr) <= Math.max(2, dpr) &&
          Math.abs(s.size.height - height * dpr) <= Math.max(2, dpr), "changed");
    s.reason = "host";
    s.state = "preview";
    active(s);
    s.port.postMessage("preview " + data);
}
async function reply(s, r) {
    active(s);
    if (r?.type === "cancel") return stop(s);
    if (r?.type === "error") {
        const stages = ["preview", "selection", "render", "annotations", "save"];
        return stop(s, stages.includes(r.message) ? r.message : "save");
    }
    if (r?.type === "saved" && s.state === "saving") return stop(s);
    validRequest(s, r);
    s.reason = "render";
    s.state = "rendering";
    await inspect(s);
    const data = await render(s, r);
    await inspect(s);
    const size = dimensions(data);
    check(size.width === r.width && size.height === r.height, "render");
    s.reason = "save";
    s.state = "saving";
    clearTimeout(s.timer);
    s.port.postMessage("render " + data);
    await release(s);
}
async function start(tab) {
    if (current || !tab?.active || !Number.isInteger(tab.id)) return;
    const s = current = {id: tab.id, windowId: tab.windowId, reason: "host", state: "opening"};
    label(s.id, "…");
    s.timer = setTimeout(() => stop(s, "changed"), 5 * 60 * 1000);
    try {
        watch(true);
        s.port = api.runtime.connectNative(HOST);
        s.port.onDisconnect.addListener(() => {
            void api.runtime.lastError;
            stop(s, s.reason === "save" ? "save" : "host");
        });
        s.port.onMessage.addListener(message => { reply(s, message).catch(e => reject(s, e)); });
        s.preparing = prepare(s);
        await s.preparing;
        active(s);
        await preview(s);
    } catch (e) { reject(s, e); }
}
function changed(id) {
    const s = current;
    if (s?.id === id && s.state !== "saving") stop(s, "changed");
}
api.action.onClicked.addListener(tab => { void start(tab); });
function activated(tab) {
    if (current?.windowId === tab.windowId && current.id !== tab.tabId) changed(current.id);
}
function updated(id, change) {
    if (change.status === "loading" || change.url !== undefined) changed(id);
}
// Do not wake a sleeping background worker for unrelated browsing activity.
// During selection the native messaging port keeps the session alive.
function watch(on) {
    const method = on ? "addListener" : "removeListener";
    api.tabs.onActivated[method](activated);
    api.tabs.onUpdated[method](updated);
    api.tabs.onDetached[method](changed);
    api.tabs.onRemoved[method](changed);
}

async function prepare() {}
async function release() {}

// Firefox paints an integer CSS rectangle and truncates the raster size.
// Request the enclosing CSS pixels, then discard only excess border pixels.
// The bitmap renderer takes ownership of the exact crop without resampling.
async function trimEdges(data, x, y, width, height) {
    const chunks = [];
    for (let i = 0; i < data.length; i += 65536) {
        const piece = data.slice(i, i + 65536);
        chunks.push(Uint8Array.fromBase64 ? Uint8Array.fromBase64(piece) :
            Uint8Array.from(atob(piece), c => c.charCodeAt(0)));
    }
    const bytes = new Blob(chunks, {type: "image/png"});
    chunks.length = 0;
    const part = await createImageBitmap(bytes, x, y, width, height);
    check(part.width === width && part.height === height, "render");
    const canvas = new OffscreenCanvas(width, height);
    canvas.getContext("bitmaprenderer").transferFromImageBitmap(part);
    const blob = await canvas.convertToBlob({type: "image/png"});
    const url = await new Promise((resolve, reject) => {
        const reader = new FileReader();
        reader.onerror = () => reject(new Error("render"));
        reader.onload = () => resolve(reader.result);
        reader.readAsDataURL(blob);
    });
    return pngData(url);
}
async function render(s, r) {
    const v = s.surface;
    const scale = v.dpr * r.percent / 100;
    // Gecko applies the tab zoom itself in drawSnapshot.
    const left = v.x + r.x / v.dpr, top = v.y + r.y / v.dpr;
    const x = Math.floor(left), y = Math.floor(top);
    const dx = Math.round((left - x) * scale), dy = Math.round((top - y) * scale);
    const rect = {x, y, width: Math.ceil((r.width + dx) / scale),
                       height: Math.ceil((r.height + dy) / scale)};
    const data = pngData(await api.tabs.captureVisibleTab(s.windowId, {
        format: "png", scale: scale / v.zoom, rect
    }));
    const size = dimensions(data, true);
    check(Math.abs(size.width - rect.width * scale) < 1.01 &&
          Math.abs(size.height - rect.height * scale) < 1.01 &&
          size.width >= r.width + dx && size.height >= r.height + dy, "render");
    if (size.width === r.width && size.height === r.height) return data;
    return trimEdges(data, dx, dy, r.width, r.height);
}
