// Opt-in native test. Only windows owned by the two new processes on a
// private desktop may be captured. No user desktop, files or clipboard.
#define wWinMain UnusedEntry
#include "../tray.c"
#undef wWinMain
typedef struct {
    int x, y, w, h;
} Box;
typedef struct {
    DWORD *pixels;
    HBITMAP bitmap;
} Frame;
typedef int (*Capture)(HWND, const Box *, int, const DWORD *, Frame *);
static DWORD pid;
static HWND app;
static BOOL CALLBACK findTestWindow(HWND w, LPARAM data) {
    (void)data;
    DWORD id = 0;
    GetWindowThreadProcessId(w, &id);
    RECT r;
    if (pid == id && IsWindowVisible(w) && GetWindowRect(w, &r) && r.right - r.left > 180 &&
        r.bottom - r.top > 100) {
        app = w;
        return FALSE;
    }
    return TRUE;
}
static RECT screens[8];
static int countScreens;
static BOOL CALLBACK addMonitor(HMONITOR m, HDC dc, LPRECT r, LPARAM data) {
    (void)m;
    (void)dc;
    (void)data;
    if (countScreens < 8)
        screens[countScreens++] = *r;
    return TRUE;
}
static BOOL verifyDpi(HWND window, RECT rect, Box a, Frame one) {
    Session s = {.cmd = SY_REGION,
                 .width = a.w,
                 .height = a.h,
                 .afterOptions = AF_WINDOW_AREA,
                 .nativeDpi = windowDensity(window, rect)};
    if (!s.nativeDpi)
        puts("physical 1:1 only");
    shot.ctl = &s;
    shot.haveFrame = TRUE;
    shot.bgra = one.pixels;
    shot.decision = CreateEventW(NULL, FALSE, FALSE, NULL);
    worker = GetCurrentProcess();
    RECT region = {3, 4, a.w - 2, a.h - 3};
    s.x = 3;
    s.y = 4;
    s.w = a.w - 5;
    s.h = a.h - 7;
    ed.scale = densityPercent(densityCount() - 1);
    BOOL ok = shot.decision && ed.scale == (s.nativeDpi ? MulDiv(s.nativeDpi, 100, 96) : 100) &&
              stageResult(region) && s.percent == 100;
    FinalPixels raw;
    if (ok && finalPixels(&s, &raw)) {
        ok = raw.width == s.w && raw.height == s.h;
        for (int y = 0; y < s.h && ok; y++)
            ok = !memcmp(raw.pixels + y * raw.stride, one.pixels + (y + s.y) * a.w + s.x, s.w * 4);
        releaseFinal(&raw);
    } else
        ok = FALSE;
    ed.scale = 100;
    if (!s.nativeDpi)
        printf("1:1 pixels ok=%d\n", ok);
    else if (ok && stageResult(region) && finalPixels(&s, &raw)) {
        ok = raw.width == MulDiv(s.w, 96, s.nativeDpi) && raw.height == MulDiv(s.h, 96, s.nativeDpi);
        int different = 0;
        for (int i = 0; i < raw.width * raw.height; i++)
            different += raw.pixels[i] != raw.pixels[0];
        ok = ok && different > 100;
        printf("native crop %ldx%ld vs 96dpi %dx%d pixels ok=%d\n", s.w, s.h, raw.width, raw.height, ok);
        releaseFinal(&raw);
    } else
        ok = FALSE;
    if (s.output)
        CloseHandle((HANDLE)(INT_PTR)s.output);
    CloseHandle(shot.decision);
    shot.decision = NULL;
    worker = NULL;
    shot.ctl = NULL;
    shot.haveFrame = FALSE;
    shot.bgra = NULL;
    ed.scale = 0;
    return ok;
}
int wmain(void) {
    testing = TRUE;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HMODULE lib = LoadLibraryW(L".\\engine\\ScreenCapture.dll");
    Capture capture = (Capture)(void *)GetProcAddress(lib, "windowRedraw");
    if (!capture)
        return 5;
    WCHAR name[64];
    swprintf(name, 64, L"ShareYQA_%lu", GetCurrentProcessId());
    HDESK desktop = CreateDesktopW(name, 0, 0, 0, GENERIC_ALL, NULL);
    if (!desktop || !SetThreadDesktop(desktop))
        return 6;
    const WCHAR *apps[] = {L"charmap.exe", L"winver.exe"};
    EnumDisplayMonitors(NULL, NULL, addMonitor, 0);
    int pass = 0;
    for (int i = 0; i < 2; i++) {
        STARTUPINFOW si = {.cb = sizeof(si),
                           .lpDesktop = name,
                           .dwFlags = STARTF_USESHOWWINDOW,
                           .wShowWindow = SW_SHOWNOACTIVATE};
        PROCESS_INFORMATION pi = {0};
        WCHAR path[MAX_PATH];
        GetSystemDirectoryW(path, MAX_PATH);
        wcscat(path, L"\\");
        wcscat(path, apps[i]);
        if (!CreateProcessW(path, NULL, 0, 0, FALSE, 0, NULL, NULL, &si, &pi))
            continue;
        app = NULL;
        pid = pi.dwProcessId;
        for (int j = 0; j < 55 && !app; j++) {
            Sleep(80);
            EnumDesktopWindows(desktop, findTestWindow, 0);
        }
        printf("%ls: ", apps[i]);
        if (app) {
            Sleep(550);
            BOOL valid = TRUE;
            for (int m = -1; m < countScreens; m++) {
                if (m >= 0) {
                    RECT screen = screens[m];
                    if (!SetWindowPos(app, NULL, screen.left + 36, screen.top + 48, 0, 0,
                                      SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE)) {
                        valid = FALSE;
                        continue;
                    }
                    Sleep(450);
                }
                RECT r = {0};
                GetWindowRect(app, &r);
                Box a = {r.left, r.top, r.right - r.left, r.bottom - r.top};
                Frame one = {0}, two = {0};
                int b = capture(app, &a, 1, 0, &one);
                int d = b ? 9 : capture(app, &a, 2, one.pixels, &two);
                printf("dpi=%u rect=%d,%d %dx%d 1x=%d 2x=%d\n", GetDpiForWindow(app), a.x, a.y, a.w, a.h, b,
                       d);
                if (b || !verifyDpi(app, r, a, one))
                    valid = FALSE;
                if (one.bitmap)
                    DeleteObject(one.bitmap);
                if (two.bitmap)
                    DeleteObject(two.bitmap);
            }
            if (valid)
                pass++;
            PostMessageW(app, WM_CLOSE, 0, 0);
        } else
            puts("unavailable");
        WaitForSingleObject(pi.hProcess, 1500);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    return pass == 2 ? 0 : 7;
}