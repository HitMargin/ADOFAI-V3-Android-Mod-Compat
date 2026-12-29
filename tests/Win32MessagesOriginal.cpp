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
static unsigned textReads = 0, textWrites = 0;

static LRESULT CALLBACK procedure(HWND window, UINT id, WPARAM w, LPARAM l)
{
    switch (id) {
    case WM_GETTEXT: ++textReads; break;
    case WM_SETTEXT: ++textWrites; break;
    case WM_TIMER: return static_cast<LRESULT>(w) + 42;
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

static void waitObjects()
{
    MSG msg{};
    HANDLE objects[] = {CreateEventW(nullptr, FALSE, FALSE, nullptr), CreateEventW(nullptr, FALSE, TRUE, nullptr)};
    if (!objects[0] || !objects[1]) { std::printf("objects-error|create|%lu\n", GetLastError()); return; }
    GetQueueStatus(QS_ALLINPUT | QS_ALLPOSTMESSAGE);
    DWORD signaled = MsgWaitForMultipleObjects(2, objects, FALSE, 0, QS_POSTMESSAGE);
    DWORD empty = MsgWaitForMultipleObjectsEx(2, objects, 0, QS_POSTMESSAGE, MWMO_ALERTABLE);
    DWORD none = MsgWaitForMultipleObjectsEx(0, nullptr, 0, 0, 0);
    std::printf("wait-objects|%lu|%lu|%lu\n", signaled, empty, none);

    PostThreadMessageW(owner, first, 15, 16);
    DWORD mismatch = MsgWaitForMultipleObjectsEx(0, nullptr, 0, QS_KEY, 0);
    DWORD posted = MsgWaitForMultipleObjects(2, objects, FALSE, 0, QS_POSTMESSAGE);
    DWORD repeated = MsgWaitForMultipleObjectsEx(0, nullptr, 0, QS_POSTMESSAGE, 0);
    DWORD afterWait = GetQueueStatus(QS_POSTMESSAGE | QS_ALLPOSTMESSAGE);
    std::printf("wait-posted|%lu|%lu|%lu|%lu\n", mismatch, posted, repeated, afterWait);
    DWORD old = MsgWaitForMultipleObjects(0, nullptr, FALSE, 0, QS_POSTMESSAGE);
    DWORD available = MsgWaitForMultipleObjectsEx(0, nullptr, 0, QS_POSTMESSAGE, MWMO_INPUTAVAILABLE);
    PeekMessageW(&msg, nullptr, first, first, PM_NOREMOVE);
    DWORD seen = MsgWaitForMultipleObjectsEx(0, nullptr, 0, QS_POSTMESSAGE, 0);
    DWORD present = MsgWaitForMultipleObjectsEx(2, objects, 0, QS_POSTMESSAGE, MWMO_INPUTAVAILABLE);
    std::printf("wait-seen|%lu|%lu|%lu|%lu\n", old, available, seen, present);
    PeekMessageW(&msg, nullptr, first, first, PM_REMOVE);

    PostThreadMessageW(owner, second, 0, 0);
    BOOL filtered = PeekMessageW(&msg, nullptr, first, first, PM_REMOVE);
    DWORD afterFilter = GetQueueStatus(QS_POSTMESSAGE | QS_ALLPOSTMESSAGE);
    PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE);
    DWORD afterRead = GetQueueStatus(QS_POSTMESSAGE | QS_ALLPOSTMESSAGE);
    std::printf("wait-filtered|%d|%lu|%lu\n", filtered != 0, afterFilter, afterRead);

    SetEvent(objects[0]);
    DWORD allEmpty = MsgWaitForMultipleObjects(1, objects, TRUE, 0, QS_POSTMESSAGE);
    DWORD retained = WaitForSingleObject(objects[0], 0);
    PostThreadMessageW(owner, first, 0, 0);
    SetEvent(objects[0]);
    DWORD partial = MsgWaitForMultipleObjectsEx(2, objects, 0, QS_POSTMESSAGE, MWMO_WAITALL);
    SetEvent(objects[1]);
    DWORD allReady = MsgWaitForMultipleObjects(2, objects, TRUE, 0, QS_POSTMESSAGE);
    DWORD consumed = WaitForMultipleObjects(2, objects, FALSE, 0);
    std::printf("wait-all|%lu|%lu|%lu|%lu|%lu\n", allEmpty, retained, partial, allReady, consumed);
    GetQueueStatus(QS_POSTMESSAGE);
    SetEvent(objects[1]);
    DWORD oldAll = MsgWaitForMultipleObjectsEx(1, &objects[1], 0, QS_POSTMESSAGE, MWMO_WAITALL);
    DWORD oldAvailable = MsgWaitForMultipleObjectsEx(1, &objects[1], 0, QS_POSTMESSAGE, MWMO_WAITALL | MWMO_INPUTAVAILABLE);
    std::printf("wait-all-old|%lu|%lu\n", oldAll, oldAvailable);
    PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE);
    PostThreadMessageW(owner, first, 0, 0);
    SetEvent(objects[1]);
    DWORD priority = MsgWaitForMultipleObjects(2, objects, FALSE, 0, QS_POSTMESSAGE);
    DWORD queued = MsgWaitForMultipleObjects(2, objects, FALSE, 0, QS_POSTMESSAGE);
    std::printf("wait-priority|%lu|%lu\n", priority, queued);
    DWORD leftover = WaitForSingleObject(objects[1], 0);
    SetEvent(objects[1]);
    DWORD availablePriority = MsgWaitForMultipleObjectsEx(2, objects, 0, QS_POSTMESSAGE, MWMO_INPUTAVAILABLE);
    DWORD availableLeft = WaitForSingleObject(objects[1], 0);
    std::printf("wait-existing-priority|%lu|%lu|%lu\n", leftover, availablePriority, availableLeft);
    DWORD beforePeek = GetQueueStatus(QS_POSTMESSAGE | QS_ALLPOSTMESSAGE);
    PostThreadMessageW(owner, second, 0, 0);
    PeekMessageW(&msg, nullptr, first, first, PM_REMOVE);
    DWORD partialPeek = GetQueueStatus(QS_POSTMESSAGE | QS_ALLPOSTMESSAGE);
    PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE);
    PostThreadMessageW(owner, second, 0, 0);
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);
    DWORD fullPeek = GetQueueStatus(QS_POSTMESSAGE | QS_ALLPOSTMESSAGE);
    std::printf("wait-status|%lu|%lu|%lu\n", beforePeek, partialPeek, fullPeek);
    PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE);

    HANDLE bad = nullptr;
    SetLastError(0);
    DWORD invalid = MsgWaitForMultipleObjectsEx(1, &bad, 0, QS_POSTMESSAGE, 0);
    std::printf("wait-invalid|%lu|%lu\n", invalid, GetLastError());
    HANDLE limit[MAXIMUM_WAIT_OBJECTS]{};
    SetLastError(0);
    DWORD overflow = MsgWaitForMultipleObjects(MAXIMUM_WAIT_OBJECTS, limit, FALSE, 0, QS_POSTMESSAGE);
    std::printf("wait-overflow|%lu|%lu\n", overflow, GetLastError());
    SetLastError(0);
    DWORD flags = MsgWaitForMultipleObjectsEx(0, nullptr, 0, QS_POSTMESSAGE, 0x80000000u);
    std::printf("wait-flags|%lu|%lu\n", flags, GetLastError());
    SetLastError(0);
    DWORD mask = MsgWaitForMultipleObjectsEx(0, nullptr, 0, 0x80000000u, 0);
    std::printf("wait-mask|%lu|%lu\n", mask, GetLastError());
    HANDLE duplicates[] = {objects[0], objects[0]};
    SetEvent(objects[0]);
    SetLastError(0);
    DWORD duplicateAny = MsgWaitForMultipleObjectsEx(2, duplicates, 0, QS_POSTMESSAGE, 0);
    DWORD anyError = GetLastError();
    SetLastError(0);
    DWORD duplicateAll = MsgWaitForMultipleObjectsEx(2, duplicates, 0, QS_POSTMESSAGE, MWMO_WAITALL);
    std::printf("wait-duplicate|%lu|%lu|%lu|%lu\n", duplicateAny, anyError, duplicateAll, GetLastError());
    for (DWORD wakeMask : {0u, 0x80000000u}) {
        SetEvent(objects[1]);
        SetLastError(0x1234);
        DWORD immediate = MsgWaitForMultipleObjectsEx(2, objects, 0, wakeMask, 0);
        DWORD immediateError = GetLastError();
        DWORD consumedEvent = WaitForSingleObject(objects[1], 0);
        ULONGLONG start = GetTickCount64();
        DWORD finite = MsgWaitForMultipleObjectsEx(0, objects, 60, wakeMask, 0);
        bool elapsed = GetTickCount64() - start >= 45;
        std::printf("wait-mask-%lu|%lu|%lu|%lu|%lu|%d\n", wakeMask, immediate, immediateError, consumedEvent, finite, elapsed);
    }
    PostThreadMessageW(owner, first, 0, 0);
    SetLastError(0);
    DWORD mixedMask = MsgWaitForMultipleObjectsEx(0, objects, 0, QS_POSTMESSAGE | 0x80000000u, MWMO_INPUTAVAILABLE);
    std::printf("wait-mixed-mask|%lu|%lu\n", mixedMask, GetLastError());
    PeekMessageW(&msg, nullptr, first, first, PM_REMOVE);
    CloseHandle(objects[1]);
    CloseHandle(objects[0]);
}

static unsigned ticks = 0, timerEvents = 0;
static HWND timerWindow = nullptr;
static UINT_PTR timerKey = 0;
static void CALLBACK timerProcedure(HWND window, UINT id, UINT_PTR key, DWORD time)
{
    ++ticks;
    if (GetCurrentThreadId() == owner && window == timerWindow && id == WM_TIMER && key == timerKey && time != 0)
        ++timerEvents;
}

static void timers(HWND window)
{
    MSG msg{};
    constexpr UINT_PTR requested = 0x1000000afULL;
    UINT_PTR threadTimer = SetTimer(nullptr, requested, 60000, nullptr);
    UINT_PTR replaced = SetTimer(nullptr, threadTimer, 20, timerProcedure);
    std::printf("timer-thread|%d|%d|%d\n", threadTimer != 0, threadTimer != requested, threadTimer == replaced);
    timerKey = replaced;
    DWORD wake = MsgWaitForMultipleObjectsEx(0, nullptr, 3000, QS_TIMER, MWMO_INPUTAVAILABLE);
    DWORD state = GetQueueStatus(QS_TIMER | QS_POSTMESSAGE);
    BOOL ready = PeekMessageW(&msg, nullptr, WM_TIMER, WM_TIMER, PM_REMOVE);
    std::printf("timer-wait|%lu|%lu|%d|%d|%d|%d|%d\n", wake, state, ready != 0, msg.hwnd == nullptr,
        msg.message == WM_TIMER, msg.wParam == replaced, msg.lParam == reinterpret_cast<LPARAM>(timerProcedure));
    BOOL killed = KillTimer(nullptr, replaced);
    SetLastError(0);
    BOOL missing = KillTimer(nullptr, replaced);
    DWORD error = GetLastError();
    if (ready) DispatchMessageW(&msg);
    std::printf("timer-dispatch|%d|%d|%lu|%u|%u\n", killed != 0, missing != 0, error, ticks, timerEvents);
    if (threadTimer != replaced) KillTimer(nullptr, threadTimer);

    timerWindow = window;
    timerKey = requested;
    UINT_PTR winTimer = SetTimer(window, requested, 60000, nullptr);
    UINT_PTR reset = SetCoalescableTimer(window, requested, 20, timerProcedure, TIMERV_NO_COALESCING);
    wake = MsgWaitForMultipleObjects(0, nullptr, FALSE, 3000, QS_TIMER);
    PostMessageW(window, first, 0, 0);
    BOOL priority = PeekMessageW(&msg, window, 0, 0, PM_REMOVE) && msg.message == first;
    ready = PeekMessageW(&msg, window, WM_TIMER, WM_TIMER, PM_NOREMOVE);
    std::printf("timer-window|%d|%d|%lu|%d|%d|%d|%d|%d\n", winTimer == requested, reset == requested, wake,
        priority != 0, ready != 0, msg.hwnd == window, msg.wParam == requested, msg.lParam == reinterpret_cast<LPARAM>(timerProcedure));
    DWORD afterPeek = GetQueueStatus(QS_TIMER | QS_POSTMESSAGE);
    killed = KillTimer(window, requested);
    BOOL retained = PeekMessageW(&msg, window, WM_TIMER, WM_TIMER, PM_REMOVE);
    if (retained) DispatchMessageA(&msg);
    std::printf("timer-retained|%lu|%d|%d|%u|%u\n", afterPeek, killed != 0, retained != 0, ticks, timerEvents);

    UINT_PTR zero = SetTimer(window, 0, 60000, nullptr);
    BOOL killZero = KillTimer(window, 0);
    std::printf("timer-zero|%d|%d\n", zero != 0, killZero != 0);
    if (zero != 0 && !killZero) KillTimer(window, zero);
    SetLastError(0);
    UINT_PTR tolerance = SetCoalescableTimer(window, 14, 1000, nullptr, 0x80000000u);
    std::printf("timer-tolerance|%d|%lu\n", tolerance != 0, GetLastError());
    if (tolerance != 0) KillTimer(window, 14);
    UINT_PTR plain = SetTimer(window, 15, 1, nullptr);
    wake = MsgWaitForMultipleObjectsEx(0, nullptr, 3000, QS_TIMER, MWMO_INPUTAVAILABLE);
    ready = PeekMessageW(&msg, window, WM_TIMER, WM_TIMER, PM_REMOVE);
    KillTimer(window, 15);
    LRESULT value = ready ? DispatchMessageW(&msg) : 0;
    std::printf("timer-plain|%d|%lu|%d|%d|%d|%lld\n", plain == 15, wake, ready != 0, msg.wParam == 15, msg.lParam == 0, value);

    timerWindow = nullptr;
    timerKey = SetTimer(nullptr, 0, 15, timerProcedure);
    wake = MsgWaitForMultipleObjectsEx(0, nullptr, 3000, QS_TIMER, MWMO_INPUTAVAILABLE);
    ready = PeekMessageW(&msg, nullptr, WM_TIMER, WM_TIMER, PM_REMOVE);
    if (ready) DispatchMessageW(&msg);
    BOOL repeat = MsgWaitForMultipleObjects(0, nullptr, FALSE, 3000, QS_TIMER) == WAIT_OBJECT_0;
    BOOL next = PeekMessageW(&msg, nullptr, WM_TIMER, WM_TIMER, PM_REMOVE);
    if (next) DispatchMessageA(&msg);
    killed = KillTimer(nullptr, timerKey);
    std::printf("timer-repeat|%lu|%d|%d|%d|%d|%u|%u\n", wake, ready != 0, repeat != 0, next != 0, killed != 0, ticks, timerEvents);

    timerWindow = window;
    timerKey = SetTimer(window, requested, 20, timerProcedure);
    wake = MsgWaitForMultipleObjectsEx(0, nullptr, 3000, QS_TIMER, MWMO_INPUTAVAILABLE);
    ready = PeekMessageW(&msg, window, WM_TIMER, WM_TIMER, PM_REMOVE);
    if (ready) DispatchMessageW(&msg);
    killed = KillTimer(window, timerKey);
    std::printf("timer-callback|%lu|%d|%d|%d|%u|%u\n", wake, ready != 0, timerKey == requested, killed != 0, ticks, timerEvents);

    timerKey = SetTimer(window, 0, 20, nullptr);
    wake = MsgWaitForMultipleObjectsEx(0, nullptr, 3000, QS_TIMER, MWMO_INPUTAVAILABLE);
    DWORD changed = GetQueueStatus(QS_TIMER);
    DWORD old = MsgWaitForMultipleObjects(0, nullptr, FALSE, 0, QS_TIMER);
    DWORD available = MsgWaitForMultipleObjectsEx(0, nullptr, 0, QS_TIMER, MWMO_INPUTAVAILABLE);
    ready = PeekMessageW(&msg, window, WM_TIMER, WM_TIMER, PM_REMOVE);
    killed = KillTimer(window, 0);
    std::printf("timer-old|%lu|%lu|%lu|%lu|%d|%d|%d|%d\n", wake, changed, old, available, ready != 0,
        timerKey != 0, msg.wParam == 0, killed != 0);

    SetTimer(window, 16, 10, nullptr);
    wake = MsgWaitForMultipleObjectsEx(0, nullptr, 3000, QS_TIMER, MWMO_INPUTAVAILABLE);
    killed = KillTimer(window, 16);
    ready = PeekMessageW(&msg, window, WM_TIMER, WM_TIMER, PM_REMOVE);
    std::printf("timer-unread|%lu|%d|%d\n", wake, killed != 0, ready != 0);
}

static void windowText(HWND window)
{
    char narrow[8]{'!', '!', '!', '!', '!', '!', '!', '!'};
    WCHAR wide[8]{L'!', L'!', L'!', L'!', L'!', L'!', L'!', L'!'};
    textReads = textWrites = 0;
    BOOL changed = SetWindowTextA(window, "Sample");
    int copied = GetWindowTextA(window, narrow, 4);
    std::printf("mixed-text|%d|%d|%d|%d|%u|%u\n", changed != 0, copied,
        narrow[0] == 'S' && narrow[2] == 'm' && narrow[3] == 0, narrow[4] == '!', textReads, textWrites);
    int single = GetWindowTextW(window, wide, 1);
    int empty = GetWindowTextA(window, narrow, 0);
    std::printf("short-text|%d|%d|%d|%d|%d\n", single, empty, wide[0] == 0, wide[1] == L'!', narrow[0] == 'S');
    single = GetClassNameW(window, wide + 1, 1);
    empty = GetClassNameA(window, narrow + 4, 0);
    std::printf("short-name|%d|%d|%d|%d|%d\n", single, empty, wide[1] == 0, wide[2] == L'!', narrow[4] == '!');
    SetLastError(0);
    BOOL notify = SendNotifyMessageW(window, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"notify"));
    DWORD notifyError = GetLastError();
    SetLastError(0);
    BOOL posted = PostMessageW(window, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"posted"));
    std::printf("notify-text|%d|%lu|%d|%lu\n", notify != 0, notifyError, posted != 0, GetLastError());
    MSG msg{};
    while (PeekMessageW(&msg, window, WM_SETTEXT, WM_SETTEXT, PM_REMOVE)) { }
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
    windowText(window);
    timers(window);
    SetTimer(window, 88, 60000, nullptr);
    BOOL destroyed = DestroyWindow(window);
    SetLastError(0);
    BOOL killed = KillTimer(window, 88);
    std::printf("timer-destroy|%d|%lu\n", killed != 0, GetLastError());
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
    waitObjects();
    messageWindow();
    keyboard();
    return 0;
}
