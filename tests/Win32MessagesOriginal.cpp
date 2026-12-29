#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <initializer_list>

// Isolated message queue and message-only window, owned by this executable.
// Observations contain no desktop, user name, PID, HWND or address values.
static constexpr UINT first = WM_APP + 31;
static constexpr UINT second = WM_APP + 32;
static unsigned events = 0;
static int callbacks = 0;
static DWORD owner = 0;

static LRESULT CALLBACK procedure(HWND window, UINT id, WPARAM w, LPARAM l)
{
    switch (id) {
    case WM_NCCREATE: events |= 1u; break;
    case WM_CREATE: {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(l);
        if (create->lpCreateParams == reinterpret_cast<void*>(static_cast<uintptr_t>(1234))) events |= 2u;
        break;
    }
    case WM_DESTROY: events |= 4u; break;
    case WM_NCDESTROY: events |= 8u; break;
    case first:
        ++callbacks;
        return static_cast<LRESULT>(w) + l;
    case second:
        return (GetCurrentThreadId() == owner ? 1 : 0) + (InSendMessage() ? 2 : 0);
    default: break;
    }
    return DefWindowProcW(window, id, w, l);
}

static void layouts()
{
    std::printf("msg|%zu|%zu|%zu|%zu|%zu|%zu\n", sizeof(MSG), offsetof(MSG, message), offsetof(MSG, wParam),
        offsetof(MSG, lParam), offsetof(MSG, time), offsetof(MSG, pt));
    std::printf("class|%zu|%zu|%zu|%zu|%zu|%zu|%zu\n", sizeof(WNDCLASSW), sizeof(WNDCLASSEXW),
        offsetof(WNDCLASSEXW, lpfnWndProc), offsetof(WNDCLASSEXW, cbWndExtra), offsetof(WNDCLASSEXW, hInstance),
        offsetof(WNDCLASSEXW, lpszClassName), offsetof(WNDCLASSEXW, hIconSm));
    std::printf("create|%zu|%zu|%zu|%zu|%zu|%zu\n", sizeof(CREATESTRUCTW), offsetof(CREATESTRUCTW, hwndParent),
        offsetof(CREATESTRUCTW, cy), offsetof(CREATESTRUCTW, style), offsetof(CREATESTRUCTW, lpszName), offsetof(CREATESTRUCTW, dwExStyle));
}

static void peek(const char* name, HWND window, UINT low, UINT high, UINT flags)
{
    MSG msg{};
    msg.message = 123;
    BOOL found = PeekMessageW(&msg, window, low, high, flags);
    std::printf("%s|%d|%u|%llu|%lld|%d\n", name, found != 0, msg.message, msg.wParam, msg.lParam, msg.hwnd == nullptr);
}

static void threadQueue()
{
    HWND onlyThreads = reinterpret_cast<HWND>(static_cast<intptr_t>(-1));
    peek("before", onlyThreads, first, second, PM_NOREMOVE);
    UINT a = RegisterWindowMessageA("AdoFai.Win32.Reference");
    UINT b = RegisterWindowMessageW(L"AdoFai.Win32.Reference");
    UINT c = RegisterWindowMessageW(L"adofai.win32.reference");
    UINT d = RegisterWindowMessageW(L"AdoFai.Win32.Second");
    std::printf("registered|%d|%d|%d|%d\n", a >= 0xc000 && a <= 0xffff, a == b, a == c, a != d);
    SetLastError(0);
    auto invalid = PostThreadMessageW(0, first, 1, 2);
    std::printf("post-invalid|%d|%lu\n", invalid != 0, GetLastError());
    auto posted = PostThreadMessageA(owner, first, 0x100000003ULL, -5);
    auto also = PostMessageW(nullptr, second, 46, 47);
    std::printf("posted|%d|%d\n", posted != 0, also != 0);
    for (int i = 0; i < 2; ++i) {
        DWORD value = GetQueueStatus(QS_POSTMESSAGE);
        std::printf("status-%d|%u|%u\n", i, static_cast<unsigned>(LOWORD(value)), static_cast<unsigned>(HIWORD(value)));
    }
    peek("first-seen", onlyThreads, first, first, PM_NOREMOVE);
    peek("second-only", onlyThreads, second, second, PM_REMOVE);
    peek("second-gone", onlyThreads, second, second, PM_REMOVE);
    MSG msg{};
    auto result = GetMessageA(&msg, onlyThreads, first, first);
    std::printf("first-get|%d|%u|%llu|%lld|%d|%d\n", result != 0, msg.message, msg.wParam, msg.lParam,
        static_cast<DWORD>(GetMessageTime()) == msg.time, DispatchMessageW(&msg) == 0);
    peek("empty", onlyThreads, first, second, PM_REMOVE);
    LPARAM saved = SetMessageExtraInfo(12345);
    LPARAM extra = GetMessageExtraInfo();
    std::printf("extra|%d|%d\n", extra == 12345, SetMessageExtraInfo(saved) == 12345);
    PostQuitMessage(22);
    peek("quit-filter", nullptr, first, second, PM_NOREMOVE);
    result = GetMessageW(&msg, nullptr, first, second);
    std::printf("quit-get|%d|%u|%llu|%lld\n", result != 0, msg.message, msg.wParam, msg.lParam);
}

static DWORD WINAPI crossThread(void* argument)
{
    HWND window = static_cast<HWND>(argument);
    DWORD_PTR reply = 0;
    LRESULT ok = SendMessageTimeoutW(window, second, 0, 0, SMTO_NORMAL, 3000, &reply);
    if (!PostThreadMessageW(owner, second, reply, ok)) return 1;
    return 0;
}

static DWORD WINAPI delayedPost(void* argument)
{
    const DWORD thread = static_cast<DWORD>(reinterpret_cast<uintptr_t>(argument));
    Sleep(300);
    PostThreadMessageW(thread, second, 13, 14);
    return 0;
}

static void waitMessage()
{
    if (!PostThreadMessageW(owner, first, 11, 12)) { std::printf("wait-error|post|%lu\n", GetLastError()); return; }
    GetQueueStatus(QS_POSTMESSAGE);
    HANDLE thread = CreateThread(nullptr, 0, delayedPost, reinterpret_cast<void*>(static_cast<uintptr_t>(owner)), 0, nullptr);
    if (!thread) { std::printf("wait-error|thread|%lu\n", GetLastError()); return; }
    const ULONGLONG started = GetTickCount64();
    const BOOL waited = WaitMessage();
    const BOOL observedNewPost = GetTickCount64() - started >= 250;
    const BOOL joined = WaitForSingleObject(thread, 2000) == WAIT_OBJECT_0;
    CloseHandle(thread);
    std::printf("wait-existing|%d|%d\n", waited != 0, observedNewPost != 0);
    if (!joined) { std::printf("wait-error|join|0\n"); return; }
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) { }
}

static void messageWindow()
{
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"AdoFaiMessageWindow";
    wc.cbWndExtra = 16;
    ATOM atom = RegisterClassExW(&wc);
    SetLastError(0);
    ATOM duplicate = RegisterClassExW(&wc);
    std::printf("window-register|%d|%d|%lu\n", atom != 0, duplicate != 0, GetLastError());
    HWND window = CreateWindowExW(0, wc.lpszClassName, L"queue sample", 0, 2, 3, 80, 40, HWND_MESSAGE,
        nullptr, wc.hInstance, reinterpret_cast<void*>(static_cast<uintptr_t>(1234)));
    if (!window) { std::printf("window-error|%lu\n", GetLastError()); return; }
    std::printf("created|%u|%d|%d|%d|%d\n", events, IsWindow(window) != 0, IsWindowUnicode(window) != 0,
        IsWindowVisible(window) != 0, FindWindowExW(HWND_MESSAGE, nullptr, wc.lpszClassName, L"queue sample") == window);
    DWORD pid = 0;
    DWORD tid = GetWindowThreadProcessId(window, &pid);
    std::printf("ids|%d|%d|%d|%d\n", tid == owner, pid == GetCurrentProcessId(), GetAncestor(window, GA_ROOT) == window,
        GetClassLongPtrW(window, GCW_ATOM) == atom);
    WCHAR label[64]{};
    char bytes[64]{};
    int n = GetClassNameW(window, label, static_cast<int>(sizeof(label) / sizeof(label[0])));
    int small = GetClassNameA(window, bytes, 4);
    std::printf("class-name|%d|%d|%d|%d\n", n, std::wcscmp(label, wc.lpszClassName) == 0, small, bytes[3] == 0);
    int length = GetWindowTextLengthA(window);
    small = GetWindowTextW(window, label, 6);
    std::printf("title|%d|%d|%d\n", length, small, std::wcscmp(label, L"queue") == 0);
    BOOL changed = SetWindowTextW(window, L"abc\u4e2d");
    n = GetWindowTextW(window, label, static_cast<int>(sizeof(label) / sizeof(label[0])));
    std::printf("title-change|%d|%d|%d|%d\n", changed != 0, n, GetWindowTextLengthW(window), std::wcscmp(label, L"abc\u4e2d") == 0);
    auto old = SetWindowLongPtrW(window, GWLP_USERDATA, 0x100000011LL);
    auto user = GetWindowLongPtrW(window, GWLP_USERDATA);
    auto extra = SetWindowLongPtrW(window, 8, -9);
    std::printf("window-data|%lld|%lld|%lld|%lld\n", old, user, extra, GetWindowLongPtrW(window, 8));
    SetLastError(0);
    auto invalid = GetWindowLongPtrW(window, 16);
    std::printf("window-data-invalid|%lld|%lu\n", invalid, GetLastError());
    BOOL busy = UnregisterClassW(wc.lpszClassName, wc.hInstance);
    std::printf("busy-class|%d|%lu\n", busy != 0, GetLastError());
    LRESULT sum = SendMessageW(window, first, 9, 10);
    LRESULT own = SendMessageA(window, second, 0, 0);
    std::printf("send|%lld|%lld|%d\n", sum, own, callbacks);
    PostMessageW(window, first, 12, -3);
    peek("thread-filter", reinterpret_cast<HWND>(static_cast<intptr_t>(-1)), first, first, PM_REMOVE);
    peek("window-peek", window, first, first, PM_NOREMOVE);
    MSG msg{};
    auto result = GetMessageW(&msg, window, first, first);
    BOOL translated = TranslateMessage(&msg);
    LRESULT dispatch = DispatchMessageW(&msg);
    std::printf("dispatch|%d|%d|%lld|%d\n", result != 0, translated != 0, dispatch, callbacks);
    HANDLE thread = CreateThread(nullptr, 0, crossThread, window, 0, nullptr);
    result = GetMessageW(&msg, nullptr, second, second);
    bool joined = WaitForSingleObject(thread, 3000) == WAIT_OBJECT_0;
    CloseHandle(thread);
    std::printf("cross|%d|%llu|%d|%d\n", result != 0, msg.wParam, msg.lParam != 0, joined);
    BOOL destroyed = DestroyWindow(window);
    std::printf("destroy|%d|%u|%d\n", destroyed != 0, events, IsWindow(window) != 0);
    SetLastError(0);
    auto post = PostMessageW(window, first, 0, 0);
    std::printf("post-destroyed|%d|%lu\n", post != 0, GetLastError());
    SetLastError(0);
    result = GetMessageW(&msg, window, first, first);
    std::printf("get-destroyed|%d|%lu\n", result, GetLastError());
    auto removed = UnregisterClassW(wc.lpszClassName, wc.hInstance);
    SetLastError(0);
    auto again = UnregisterClassW(wc.lpszClassName, wc.hInstance);
    std::printf("unregister|%d|%d|%lu\n", removed != 0, again != 0, GetLastError());
}

static void keyboard()
{
    HKL layout = LoadKeyboardLayoutW(L"00000409", KLF_NOTELLSHELL);
    if (!layout) { std::printf("layout-error|%lu\n", GetLastError()); return; }
    for (unsigned state : {0u, 1u, 2u, 3u, 4u, 5u, 8u, 12u}) {
        BYTE keys[256]{};
        if (state & 1) keys[VK_SHIFT] = 0x80;
        if (state & 2) keys[VK_CAPITAL] = 1;
        if (state & 4) keys[VK_CONTROL] = 0x80;
        if (state & 8) keys[VK_MENU] = 0x80;
        std::printf("unicode-%u", state);
        for (unsigned key = 0; key <= 255; ++key) {
            WCHAR text[8]{};
            UINT scan = MapVirtualKeyExW(key, MAPVK_VK_TO_VSC, layout);
            int n = ToUnicodeEx(key, scan, keys, text, static_cast<int>(sizeof(text) / sizeof(text[0])), 4, layout);
            std::printf("|%d", n == 1 ? static_cast<int>(text[0]) : n == 0 ? -1 : -2);
        }
        std::printf("\n");
    }
}

int main()
{
    owner = GetCurrentThreadId();
    layouts();
    threadQueue();
    waitMessage();
    messageWindow();
    keyboard();
    return 0;
}
