/* A small window "Preparing the mod" for the first start, if it takes longer than a moment. It has a thread of its own,
 * never takes the focus from the game, and is gone before the game goes on. */
#ifndef STANDALONE_PROGRESS_H
#define STANDALONE_PROGRESS_H
#include <windows.h>
#include <stdio.h>

#ifndef STANDALONE_TEST
enum { SA_MOMENT = 700 };                                       /* milliseconds: no window for less */
#else
enum { SA_MOMENT = 3600000 };                                   /* tests show nothing */
#endif
static struct { HANDLE over, thread; HWND window; HFONT font; wchar_t text[160]; int dpi; volatile LONG part; } sa_show;     /* part: of 1000 */

static int sa_scaled(int n) { return MulDiv(n, sa_show.dpi, 96); }
static void sa_draw(HDC dc, RECT all) {
    HGDIOBJ old = SelectObject(dc, sa_show.font);
    RECT text = {sa_scaled(20), sa_scaled(14), all.right - sa_scaled(20), all.bottom - sa_scaled(36)};
    RECT bar = {sa_scaled(20), all.bottom - sa_scaled(26), all.right - sa_scaled(20), all.bottom - sa_scaled(16)};
    FillRect(dc, &all, GetSysColorBrush(COLOR_WINDOW));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    DrawTextW(dc, sa_show.text, -1, &text, DT_CENTER | DT_WORDBREAK | DT_END_ELLIPSIS | DT_NOPREFIX);
    FillRect(dc, &bar, GetSysColorBrush(COLOR_BTNFACE));
    bar.right = bar.left + MulDiv(bar.right - bar.left, sa_show.part, 1000);
    FillRect(dc, &bar, GetSysColorBrush(COLOR_HIGHLIGHT));
    SelectObject(dc, old);
}
static LRESULT CALLBACK sa_window(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (message == WM_TIMER) { InvalidateRect(window, NULL, FALSE); return 0; }
    if (message == WM_ERASEBKGND) return 1;
    if (message != WM_PAINT) return DefWindowProcW(window, message, w, l);
    PAINTSTRUCT paint;
    RECT all;
    HDC screen = BeginPaint(window, &paint);
    GetClientRect(window, &all);
    HDC dc = CreateCompatibleDC(screen);                        /* drawn aside, so that nothing flickers */
    HBITMAP picture = CreateCompatibleBitmap(screen, all.right, all.bottom);
    HGDIOBJ old = SelectObject(dc, picture);
    sa_draw(dc, all);
    BitBlt(screen, 0, 0, all.right, all.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    DeleteObject(picture);
    DeleteDC(dc);
    EndPaint(window, &paint);
    return 0;
}
static void sa_ready_to_draw(void) {
    NONCLIENTMETRICSW metrics = {.cbSize = sizeof metrics};
    HDC screen = GetDC(NULL);
    sa_show.dpi = max(GetDeviceCaps(screen, LOGPIXELSX), 96);
    ReleaseDC(NULL, screen);
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof metrics, &metrics, 0);
    sa_show.font = CreateFontIndirectW(&metrics.lfMessageFont);
}
static DWORD WINAPI sa_progress_thread(void *unused) {
    (void)unused;
    if (WaitForSingleObject(sa_show.over, SA_MOMENT) != WAIT_TIMEOUT) return 0;
    const WNDCLASSW kind = {.lpfnWndProc = sa_window, .hInstance = GetModuleHandleW(NULL), .hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_WAIT), .lpszClassName = L"TORStandaloneProgress"};
    sa_ready_to_draw();
    RegisterClassW(&kind);
    const int width = sa_scaled(420), height = sa_scaled(96);
    sa_show.window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kind.lpszClassName, L"", WS_POPUP | WS_BORDER,
        (GetSystemMetrics(SM_CXSCREEN) - width) / 2, (GetSystemMetrics(SM_CYSCREEN) - height) / 2, width, height, NULL, NULL, kind.hInstance, NULL);
    if (sa_show.window) {
        ShowWindow(sa_show.window, SW_SHOWNOACTIVATE);
        SetTimer(sa_show.window, 1, 50, NULL);
        while (MsgWaitForMultipleObjects(1, &sa_show.over, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
            for (MSG message; PeekMessageW(&message, NULL, 0, 0, PM_REMOVE);) DispatchMessageW(&message);
        DestroyWindow(sa_show.window);
    }
    if (sa_show.font) DeleteObject(sa_show.font);
    UnregisterClassW(kind.lpszClassName, kind.hInstance);
    return 0;
}
static void sa_progress_start(const wchar_t *title) {
    swprintf(sa_show.text, sizeof sa_show.text / sizeof *sa_show.text, L"Preparing %ls...\nThis is only needed once.", *title ? title : L"the mod");
    if ((sa_show.over = CreateEventW(NULL, TRUE, FALSE, NULL))) sa_show.thread = CreateThread(NULL, 0, sa_progress_thread, NULL, 0, NULL);
}
static void sa_progress(int done, int all) { if (all > 0) InterlockedExchange(&sa_show.part, MulDiv(done, 1000, all)); }
static void sa_progress_end(void) {
    if (sa_show.over) SetEvent(sa_show.over);
    if (sa_show.thread) { WaitForSingleObject(sa_show.thread, INFINITE); CloseHandle(sa_show.thread); }
    if (sa_show.over) CloseHandle(sa_show.over);
    sa_show.over = sa_show.thread = NULL;
}
#endif
