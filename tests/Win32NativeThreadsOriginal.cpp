#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include <winsock2.h>
#include <windows.h>
#include <objbase.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <thread>

static const GUID classId = {0x37c1c5b6,0x742e,0x4cd8,{0x9e,0x92,0xd5,0x1f,0x71,0x93,0x12,0x0a}};

class Factory final : public IClassFactory {
public:
    volatile LONG references = 1;
    std::atomic<DWORD> lastRelease{0};
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **value) override {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (iid != IID_IUnknown && iid != IID_IClassFactory) return E_NOINTERFACE;
        *value = static_cast<IClassFactory *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&references));
    }
    ULONG STDMETHODCALLTYPE Release() override {
        lastRelease.store(GetCurrentThreadId());
        return static_cast<ULONG>(InterlockedDecrement(&references));
    }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *, REFIID, void **value) override {
        if (value) *value = nullptr;
        return E_NOTIMPL;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL) override { return S_OK; }
    LONG Count() { return InterlockedCompareExchange(&references, 0, 0); }
};

static void apartment(const char *label, const char *phase) {
    APTTYPE type = APTTYPE_CURRENT;
    APTTYPEQUALIFIER qualifier = APTTYPEQUALIFIER_NONE;
    HRESULT result = CoGetApartmentType(&type, &qualifier);
    std::printf("%s-%s|%08lX|%d|%d\n", label, phase, static_cast<unsigned long>(result), type, qualifier);
}

static HRESULT nullToken() {
    __try { return CoGetContextToken(nullptr); }
    __except(EXCEPTION_EXECUTE_HANDLER) { return static_cast<HRESULT>(GetExceptionCode()); }
}

static void token(const char *label, const char *phase) {
    ULONG_PTR value = 0x1234;
    HRESULT result = CoGetContextToken(&value);
    std::printf("%s-%s|%08lX|%d|%d\n", label, phase, static_cast<unsigned long>(result), value != 0, value == 0x1234);
}

static void messages(const char *label) {
    MSG message{};
    DWORD thread = GetCurrentThreadId();
    SetLastError(0);
    BOOL posted = PostThreadMessageW(thread, WM_APP + 71, 0x1122, 0x3344);
    std::printf("%s-queue-before|%d|%lu\n", label, posted != FALSE, GetLastError());
    BOOL found = PeekMessageW(&message, nullptr, WM_APP + 71, WM_APP + 71, PM_REMOVE);
    std::printf("%s-queue-create|%d\n", label, found != FALSE);
    SetLastError(0x55aa);
    posted = PostThreadMessageW(thread, WM_APP + 71, 0x1122, 0x3344);
    std::printf("%s-queue-post|%d|%lu\n", label, posted != FALSE, GetLastError());
    const UINT modes[] = {PM_NOREMOVE, PM_REMOVE};
    for (UINT remove : modes) {
        message = MSG{};
        found = PeekMessageW(&message, nullptr, WM_APP + 71, WM_APP + 71, remove);
        bool matches = found && !message.hwnd && message.message == WM_APP + 71 &&
            message.wParam == 0x1122 && message.lParam == 0x3344;
        std::printf("%s-queue-read-%u|%d|%d\n", label, remove, found != FALSE, matches);
    }
    found = PeekMessageW(&message, nullptr, WM_APP + 71, WM_APP + 71, PM_REMOVE);
    std::printf("%s-queue-empty|%d\n", label, found != FALSE);
}

static void worker(const char *label, DWORD mode, bool balanced, Factory *factory, DWORD *threadId) {
    *threadId = GetCurrentThreadId();
    messages(label);
    apartment(label, "before");
    token(label, "token-before");
    HRESULT result = CoInitializeEx(nullptr, mode);
    std::printf("%s-initialize|%08lX\n", label, static_cast<unsigned long>(result));
    apartment(label, "initialized");
    result = CoInitializeEx(nullptr, mode);
    std::printf("%s-repeat|%08lX\n", label, static_cast<unsigned long>(result));
    ULONG_PTR first = 0, second = 0;
    result = CoGetContextToken(&first);
    std::printf("%s-token-first|%08lX|%d\n", label, static_cast<unsigned long>(result), first != 0);
    result = CoGetContextToken(&second);
    std::printf("%s-token-second|%08lX|%d\n", label, static_cast<unsigned long>(result), first != 0 && first == second);
    std::printf("%s-token-null|%08lX\n", label, static_cast<unsigned long>(nullToken()));
    DWORD cookie = 0;
    result = CoRegisterClassObject(classId, factory, CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE, &cookie);
    std::printf("%s-register|%08lX|%d|%ld\n", label, static_cast<unsigned long>(result), cookie != 0, factory->Count());
    CoUninitialize();
    apartment(label, "one-uninitialize");
    if (balanced) {
        CoUninitialize();
        apartment(label, "two-uninitialize");
        token(label, "token-after");
    }
}

static void run(const char *label, DWORD mode, bool balanced) {
    // Keep the native object valid through teardown and post-exit checks.
    auto *factory = new Factory();
    DWORD id = 0;
    std::atomic<DWORD> ready{0};
    std::atomic<bool> proceed{false};
    std::thread thread([&] {
        ready.store(GetCurrentThreadId());
        while (!proceed.load()) Sleep(0);
        worker(label, mode, balanced, factory, &id);
    });
    while (!ready.load()) Sleep(1);
    SetLastError(0);
    BOOL posted = PostThreadMessageW(ready.load(), WM_APP + 71, 0x1122, 0x3344);
    std::printf("%s-queue-other-before|%d|%lu\n", label, posted != FALSE, GetLastError());
    proceed.store(true);
    thread.join();
    std::printf("%s-after-exit|%ld|%d\n", label, factory->Count(),
        factory->Count() == 1 && factory->lastRelease.load() == id);
    SetLastError(0);
    posted = PostThreadMessageW(id, WM_APP + 71, 0x1122, 0x3344);
    std::printf("%s-queue-after-exit|%d|%lu\n", label, posted != FALSE, GetLastError());
    apartment(label, "main-after-exit");
}

static void sharedMta() {
    auto *factory = new Factory();
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    std::printf("shared-initialize|%08lX\n", static_cast<unsigned long>(result));
    ULONG_PTR owner = 0;
    result = CoGetContextToken(&owner);
    std::printf("shared-token-owner|%08lX|%d\n", static_cast<unsigned long>(result), owner != 0);
    DWORD ownerId = GetCurrentThreadId();
    std::thread([&] {
        apartment("shared", "implicit-before");
        ULONG_PTR implicit = 0;
        result = CoGetContextToken(&implicit);
        std::printf("shared-token-implicit|%08lX|%d\n", static_cast<unsigned long>(result), owner != 0 && owner == implicit);
        apartment("shared", "implicit-after");
        result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        std::printf("shared-worker-initialize|%08lX\n", static_cast<unsigned long>(result));
        DWORD cookie = 0;
        result = CoRegisterClassObject(classId, factory, CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE, &cookie);
        std::printf("shared-worker-register|%08lX|%d|%ld\n", static_cast<unsigned long>(result), cookie != 0, factory->Count());
    }).join();
    std::printf("shared-worker-exited|%ld\n", factory->Count());
    apartment("shared", "owner-still-initialized");
    CoUninitialize();
    std::printf("shared-owner-uninitialized|%ld|%d\n", factory->Count(),
        factory->Count() == 1 && factory->lastRelease.load() == ownerId);
    apartment("shared", "all-exited");
}

static void implicitMode(DWORD mode) {
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    std::printf("implicit-%lu-owner-initialize|%08lX\n", mode, static_cast<unsigned long>(result));
    std::thread([&] {
        ULONG_PTR before = 0, after = 0;
        result = CoGetContextToken(&before);
        std::printf("implicit-%lu-token-before|%08lX|%d\n", mode, static_cast<unsigned long>(result), before != 0);
        result = CoInitializeEx(nullptr, mode);
        std::printf("implicit-%lu-initialize|%08lX\n", mode, static_cast<unsigned long>(result));
        ULONG_PTR changed = 0;
        HRESULT tokenResult = CoGetContextToken(&changed);
        std::printf("implicit-%lu-token-changed|%08lX|%d\n", mode, static_cast<unsigned long>(tokenResult), before != 0 && before == changed);
        if (SUCCEEDED(result)) CoUninitialize();
        tokenResult = CoGetContextToken(&after);
        std::printf("implicit-%lu-token-after|%08lX|%d\n", mode, static_cast<unsigned long>(tokenResult), before != 0 && before == after);
    }).join();
    CoUninitialize();
}

static void addressText() {
    in_addr address{};
    address.s_addr = 0x0100007f;
    SetLastError(0x55aa);
    const char *first = inet_ntoa(address);
    std::printf("address-main-first|%d|%d|%lu\n", first != nullptr,
        first && std::strcmp(first, "127.0.0.1") == 0, GetLastError());
    std::thread([&] {
        in_addr other{};
        other.s_addr = 0x0200007f;
        SetLastError(0x55aa);
        const char *text = inet_ntoa(other);
        std::printf("address-worker-first|%d|%d|%lu\n", text != nullptr && text != first,
            text && std::strcmp(text, "127.0.0.2") == 0, GetLastError());
        other.s_addr = 0x0300007f;
        SetLastError(0x55aa);
        const char *repeated = inet_ntoa(other);
        std::printf("address-worker-repeat|%d|%d|%lu\n", text != nullptr && text == repeated,
            repeated && std::strcmp(repeated, "127.0.0.3") == 0, GetLastError());
    }).join();
    std::printf("address-main-preserved|%d\n", first && std::strcmp(first, "127.0.0.1") == 0);
    address.s_addr = 0x0400007f;
    SetLastError(0x55aa);
    const char *repeated = inet_ntoa(address);
    std::printf("address-main-repeat|%d|%d|%lu\n", first != nullptr && first == repeated,
        repeated && std::strcmp(repeated, "127.0.0.4") == 0, GetLastError());
}


struct WindowSnapshot {
    int count = 0, owner = 0, valid = 0, property = 0;
    HRESULT apartmentResult = E_UNEXPECTED;
    APTTYPE apartment = APTTYPE_CURRENT;
    APTTYPEQUALIFIER qualifier = APTTYPEQUALIFIER_NONE;
};

struct WindowLifetime {
    const char *label;
    const wchar_t *className;
    bool explicitDestroy, pendingSend;
    std::atomic<int> ready{0}, proceed{0};
    HWND window = nullptr;
    DWORD owner = 0;
    int order = 0, sendSeen = 0, sendDelivered = 0;
    LRESULT sendResult = 0;
    DWORD_PTR sendOutput = 0x1234;
    DWORD sendError = 0;
    WindowSnapshot destroyed, nonclient;
};

static const wchar_t *lifetimeProperty = L"Win32LifetimeProperty";

static void windowSnapshot(WindowLifetime *state, HWND window, WindowSnapshot *snapshot) {
    ++snapshot->count;
    snapshot->owner = GetCurrentThreadId() == state->owner;
    snapshot->valid = IsWindow(window) != FALSE;
    snapshot->property = GetPropW(window, lifetimeProperty) == reinterpret_cast<HANDLE>(static_cast<INT_PTR>(0x5678));
    snapshot->apartmentResult = CoGetApartmentType(&snapshot->apartment, &snapshot->qualifier);
}

static LRESULT CALLBACK lifetimeProcedure(HWND window, UINT message, WPARAM w, LPARAM l) {
    WindowLifetime *state = reinterpret_cast<WindowLifetime *>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        state = static_cast<WindowLifetime *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    }
    if (state && message == WM_DESTROY) {
        state->order = state->order * 10 + 1;
        windowSnapshot(state, window, &state->destroyed);
    }
    if (state && message == WM_NCDESTROY) {
        state->order = state->order * 10 + 2;
        windowSnapshot(state, window, &state->nonclient);
    }
    if (state && message == WM_APP + 72) ++state->sendDelivered;
    return DefWindowProcW(window, message, w, l);
}

static void printSnapshot(const char *label, const char *phase, const WindowSnapshot &snapshot) {
    std::printf("%s-%s|%d|%d|%d|%d|%08lX|%d|%d\n", label, phase,
        snapshot.count, snapshot.owner, snapshot.valid, snapshot.property,
        static_cast<unsigned long>(snapshot.apartmentResult), snapshot.apartment, snapshot.qualifier);
}

static void windowLifetime(const char *label, const wchar_t *className, bool explicitDestroy, bool pendingSend) {
    WindowLifetime state;
    state.label = label;
    state.className = className;
    state.explicitDestroy = explicitDestroy;
    state.pendingSend = pendingSend;
    HINSTANCE instance = GetModuleHandleW(nullptr);
    std::thread owner([&] {
        state.owner = GetCurrentThreadId();
        HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        std::printf("%s-initialize|%08lX\n", label, static_cast<unsigned long>(initialized));
        WNDCLASSEXW type{};
        type.cbSize = static_cast<UINT>(sizeof(type));
        type.lpfnWndProc = lifetimeProcedure;
        type.hInstance = instance;
        type.lpszClassName = className;
        ATOM atom = RegisterClassExW(&type);
        std::printf("%s-register|%d\n", label, atom != 0);
        state.window = CreateWindowExW(0, className, L"Thread lifetime", 0, 0, 0, 0, 0, HWND_MESSAGE,
            nullptr, instance, &state);
        BOOL property = state.window ? SetPropW(state.window, lifetimeProperty, reinterpret_cast<HANDLE>(static_cast<INT_PTR>(0x5678))) : FALSE;
        std::printf("%s-create|%d|%d\n", label, state.window != nullptr, property != FALSE);
        state.ready.store(1);
        while (!state.proceed.load()) Sleep(1);
        if (pendingSend && state.window) {
            ULONGLONG started = GetTickCount64();
            while (!(GetQueueStatus(QS_SENDMESSAGE) & (QS_SENDMESSAGE << 16)) && GetTickCount64() - started < 5000) Sleep(1);
            state.sendSeen = (GetQueueStatus(QS_SENDMESSAGE) & (QS_SENDMESSAGE << 16)) != 0;
        }
        if (explicitDestroy) {
            BOOL destroyed = DestroyWindow(state.window);
            std::printf("%s-explicit-destroy|%d\n", label, destroyed != FALSE);
            CoUninitialize();
        }
    });
    while (!state.ready.load()) Sleep(1);
    DWORD process = 0;
    DWORD thread = GetWindowThreadProcessId(state.window, &process);
    std::printf("%s-before-exit|%d|%d|%d\n", label, IsWindow(state.window) != FALSE,
        thread == state.owner, process == GetCurrentProcessId());
    if (explicitDestroy && !pendingSend) {
        SetLastError(0x55aa);
        DWORD_PTR output = 0x1234;
        LRESULT sent = SendMessageTimeoutW(state.window, WM_APP + 72, 0x1122, 0x3344, SMTO_BLOCK, 50, &output);
        std::printf("%s-timeout|%d|%llu|%lu\n", label, sent != 0, static_cast<unsigned long long>(output), GetLastError());
    }
    SetLastError(0);
    BOOL destroyed = DestroyWindow(state.window);
    std::printf("%s-other-destroy|%d|%lu\n", label, destroyed != FALSE, GetLastError());
    SetLastError(0);
    BOOL removed = UnregisterClassW(className, instance);
    std::printf("%s-unregister-busy|%d|%lu\n", label, removed != FALSE, GetLastError());
    std::thread sender;
    if (pendingSend && state.window) sender = std::thread([&] {
        SetLastError(0x55aa);
        state.sendResult = SendMessageTimeoutW(state.window, WM_APP + 72, 0x1122, 0x3344,
            SMTO_BLOCK | SMTO_ERRORONEXIT, 10000, &state.sendOutput);
        state.sendError = GetLastError();
    });
    state.proceed.store(1);
    owner.join();
    if (sender.joinable()) sender.join();
    printSnapshot(label, "destroyed", state.destroyed);
    printSnapshot(label, "nonclient", state.nonclient);
    std::printf("%s-order|%d\n", label, state.order);
    if (pendingSend) std::printf("%s-pending-send|%d|%d|%d|%d|%lu\n", label, state.sendSeen,
        state.sendDelivered, state.sendResult != 0, state.sendOutput == 0x1234, state.sendError);
    SetLastError(0);
    BOOL valid = IsWindow(state.window);
    std::printf("%s-after-exit|%d|%lu\n", label, valid != FALSE, GetLastError());
    SetLastError(0);
    BOOL posted = PostMessageW(state.window, WM_APP + 72, 0x1122, 0x3344);
    std::printf("%s-post-after-exit|%d|%lu\n", label, posted != FALSE, GetLastError());
    SetLastError(0);
    removed = UnregisterClassW(className, instance);
    std::printf("%s-unregister|%d|%lu\n", label, removed != FALSE, GetLastError());
    SetLastError(0x55aa);
    DWORD_PTR output = 0x1234;
    LRESULT sent = SendMessageTimeoutW(state.window, WM_APP + 72, 0x1122, 0x3344, SMTO_BLOCK, 50, &output);
    std::printf("%s-send-after-exit|%d|%llu|%lu\n", label, sent != 0, static_cast<unsigned long long>(output), GetLastError());
}


static std::atomic<int> timedDispatches{0};
static DWORD timedProcedureDelay, timedBefore, timedAfter, timedReplied;
static BOOL timedReplySucceeded;

static LRESULT CALLBACK sendFailureProcedure(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (message == WM_NCCREATE) return TRUE;
    if (message == WM_APP + 73) return 42;
    if (message == WM_APP + 74) {
        timedDispatches++;
        if (timedProcedureDelay != 0) {
            timedBefore = InSendMessageEx(nullptr);
            Sleep(timedProcedureDelay);
            timedAfter = InSendMessageEx(nullptr);
            timedReplySucceeded = ReplyMessage(44);
            timedReplied = InSendMessageEx(nullptr);
        }
        return 43;
    }
    return DefWindowProcW(window, message, w, l);
}

struct TimedReceiver {
    std::atomic<bool> ready{false}, finished{false};
    const wchar_t *name;
    HINSTANCE instance;
    HWND window = nullptr, sender = nullptr;
    DWORD initialIdle = 0, dispatchDelay = 50;
    bool awaitFinish = false;
    int inputWait = 0;
    BOOL earlyHung = FALSE, lateHung = FALSE;
    DWORD earlyError = 0, lateError = 0;
    BOOL earlySenderHung = FALSE, lateSenderHung = FALSE;
    DWORD earlySenderError = 0, lateSenderError = 0;
};
static void receiveTimed(TimedReceiver *state) {
    state->window = CreateWindowExW(0, state->name, L"Timed receive", 0, 0, 0, 0, 0,
        HWND_MESSAGE, nullptr, state->instance, nullptr);
    MSG message{};
    PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);
    if (state->initialIdle != 0) Sleep(state->initialIdle);
    state->ready = true;
    if (state->inputWait == 3) WaitMessage();
    else if (state->inputWait == 2)
        MsgWaitForMultipleObjectsEx(0, nullptr, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    else if (state->inputWait == 1) GetMessageW(&message, nullptr, 0, 0);
    else {
        if (state->awaitFinish) while (!state->finished) Sleep(1);
        else while (!state->finished && !(GetQueueStatus(QS_SENDMESSAGE) & (QS_SENDMESSAGE << 16))) Sleep(1);
        if (state->dispatchDelay != 0) Sleep(state->dispatchDelay);
        PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);
    }
    if (state->inputWait >= 2 && timedProcedureDelay != 0) {
        while (timedDispatches == 0 && !state->finished) {
            PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);
            if (timedDispatches == 0) Sleep(1);
        }
    }
    while (!state->finished) Sleep(1);
    DestroyWindow(state->window);
}
static void observeTimed(TimedReceiver *state) {
    while (timedDispatches == 0 && !state->finished) Sleep(1);
    if (timedDispatches == 0) return;
    Sleep(500);
    SetLastError(0x55aa);
    state->earlyHung = IsHungAppWindow(state->window);
    state->earlyError = GetLastError();
    SetLastError(0x55aa);
    state->earlySenderHung = IsHungAppWindow(state->sender);
    state->earlySenderError = GetLastError();
    Sleep(5000);
    SetLastError(0x55aa);
    state->lateHung = IsHungAppWindow(state->window);
    state->lateError = GetLastError();
    SetLastError(0x55aa);
    state->lateSenderHung = IsHungAppWindow(state->sender);
    state->lateSenderError = GetLastError();
}

static void timedSendVariants(const wchar_t *name, HINSTANCE instance, HWND sender) {
    const char *labels[] = {"zero", "nonhung", "normal", "abort", "combined", "started", "replied",
        "nonhung-expired", "abort-expired", "waiting", "started-nonhung", "started-combined", "waiting-msg",
        "waiting-active", "waiting-msg-active", "waiting-only-active", "zero-active"};
    const UINT flags[] = {1, 9, 1, 3, 11, 1, 1, 9, 3, 9, 9, 11, 9, 9, 9, 8, 1};
    const UINT timeouts[] = {0, 1, 1, 1, 1, 100, 1000, 1, 1000, 1, 100, 100, 1, 100, 100, 100, 0};
    const DWORD procedureDelays[] = {0, 0, 0, 0, 0, 300, 50, 0, 0, 0, 300, 300, 0, 6500, 6500, 6500, 6500};
    const int waits[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 2, 1, 2, 3, 0};
    for (unsigned index = 0; index < 17; index++) {
        TimedReceiver state;
        state.name = name;
        state.instance = instance;
        state.awaitFinish = index == 7 || index == 8;
        state.initialIdle = state.awaitFinish ? 5500 : 0;
        state.dispatchDelay = index >= 5 ? 0 : 50;
        state.inputWait = waits[index];
        state.sender = sender;
        timedDispatches = 0;
        timedProcedureDelay = procedureDelays[index];
        timedBefore = timedAfter = timedReplied = 0;
        timedReplySucceeded = FALSE;
        std::thread worker(receiveTimed, &state);
        while (!state.ready) Sleep(1);
        std::printf("send-bound-%s-create|%d\n", labels[index], state.window != nullptr);
        if (index == 9 || index == 12 || index == 14) Sleep(5500);
        SetLastError(0x55aa);
        BOOL hung = IsHungAppWindow(state.window);
        std::printf("send-bound-%s-hung|%d|%lu\n", labels[index], hung != FALSE, GetLastError());
        ULONGLONG started = GetTickCount64();
        if (index >= 13) {
            SetLastError(0x55aa);
            BOOL senderHung = IsHungAppWindow(sender);
            std::printf("send-bound-%s-sender-before|%d|%lu\n", labels[index], senderHung != FALSE, GetLastError());
        }
        SetLastError(0x55aa);
        std::thread observer;
        if (index >= 13) observer = std::thread(observeTimed, &state);
        DWORD_PTR output = 0x1234;
        LRESULT sent = SendMessageTimeoutW(state.window, WM_APP + 74, 0x1122, 0x3344,
            flags[index], timeouts[index], &output);
        DWORD error = GetLastError();
        ULONGLONG elapsed = GetTickCount64() - started;
        state.finished = true;
        if (state.inputWait) PostMessageW(state.window, WM_APP + 75, 0, 0);
        worker.join();
        if (observer.joinable()) observer.join();
        SetLastError(0x55aa);
        hung = IsHungAppWindow(state.window);
        DWORD invalidError = GetLastError();
        std::printf("send-bound-%s|%d|%llu|%lu\n", labels[index], sent != 0,
            static_cast<unsigned long long>(output), error);
        std::printf("send-bound-%s-delivered|%d\n", labels[index], timedDispatches.load());
        if (timedProcedureDelay != 0) std::printf("send-bound-%s-state|%lu|%lu|%d|%lu\n",
            labels[index], timedBefore, timedAfter, timedReplySucceeded != FALSE, timedReplied);
        if (index == 8) std::printf("send-bound-%s-fast|%d\n", labels[index], elapsed < 500);
        if (index >= 13) std::printf("send-bound-%s-progress|%d|%lu|%d|%lu\n", labels[index],
            state.earlyHung != FALSE, state.earlyError, state.lateHung != FALSE, state.lateError);
        if (index >= 13) std::printf("send-bound-%s-sender|%d|%lu|%d|%lu\n", labels[index],
            state.earlySenderHung != FALSE, state.earlySenderError, state.lateSenderHung != FALSE, state.lateSenderError);
        std::printf("send-bound-%s-destroyed|%d|%lu\n", labels[index], hung != FALSE, invalidError);
    }
}

static void guiThreadState() {
    std::thread worker([] {
        const BOOL convert[] = {FALSE, TRUE, FALSE, TRUE};
        for (unsigned index = 0; index < 4; index++) {
            SetLastError(0x55aa);
            BOOL gui = IsGUIThread(convert[index]);
            std::printf("gui-state-%u|%d|%lu\n", index, gui != FALSE, GetLastError());
        }
        BOOL posted = PostThreadMessageW(GetCurrentThreadId(), WM_APP + 76, 0, 0);
        MSG message{};
        BOOL read = PeekMessageW(&message, nullptr, WM_APP + 76, WM_APP + 76, PM_REMOVE);
        std::printf("gui-state-queue|%d|%d|%u\n", posted != FALSE, read != FALSE, message.message);
    });
    worker.join();
}

static void sendFailureVariants() {
    const wchar_t *name = L"NativeThreadTimedSendFailures";
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW type{};
    type.cbSize = static_cast<UINT>(sizeof(type));
    type.lpfnWndProc = sendFailureProcedure;
    type.hInstance = instance;
    type.lpszClassName = name;
    ATOM atom = RegisterClassExW(&type);
    std::printf("send-failure-register|%d\n", atom != 0);
    HWND window = CreateWindowExW(0, name, L"Timed send failures", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, instance, nullptr);
    std::printf("send-failure-create|%d\n", window != nullptr);
    const UINT modes[] = {0, 0x3f, 0xff, 0xffff, 0xffffffffu};
    for (unsigned index = 0; index < 37; index++) {
        UINT flags = index < 5 ? modes[index] : (1u << (index - 5));
        SetLastError(0x55aa);
        DWORD_PTR output = 0x1234;
        LRESULT sent = SendMessageTimeoutW(window, WM_APP + 73, 0x1122, 0x3344, flags, 0, &output);
        std::printf("send-failure-flags-%u|%d|%llu|%lu\n", flags, sent != 0,
            static_cast<unsigned long long>(output), GetLastError());
    }
    SetLastError(0x55aa);
    LRESULT sent = SendMessageTimeoutW(window, WM_APP + 73, 0x1122, 0x3344, 0, 0, nullptr);
    std::printf("send-failure-null-output|%d|%lu\n", sent != 0, GetLastError());
    SetLastError(0x55aa);
    DWORD_PTR output = 0x1234;
    sent = SendMessageTimeoutW(nullptr, WM_APP + 73, 0x1122, 0x3344, 0, 50, &output);
    std::printf("send-failure-null-window|%d|%llu|%lu\n", sent != 0,
        static_cast<unsigned long long>(output), GetLastError());
    timedSendVariants(name, instance, window);
    DestroyWindow(window);
    UnregisterClassW(name, instance);
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    apartment("main", "initial");
    token("main", "token-before");
    std::printf("main-token-null|%08lX\n", static_cast<unsigned long>(nullToken()));
    run("sta-balanced", COINIT_APARTMENTTHREADED, true);
    run("mta-balanced", COINIT_MULTITHREADED, true);
    run("sta-abandoned", COINIT_APARTMENTTHREADED, false);
    run("sta-after-abandon", COINIT_APARTMENTTHREADED, true);
    run("mta-abandoned", COINIT_MULTITHREADED, false);
    run("mta-after-abandon", COINIT_MULTITHREADED, true);
    sharedMta();
    implicitMode(COINIT_MULTITHREADED);
    implicitMode(COINIT_APARTMENTTHREADED);
    addressText();
    windowLifetime("window-explicit", L"NativeThreadWindowExplicit", true, false);
    windowLifetime("window-abandoned", L"NativeThreadWindowAbandoned", false, false);
    windowLifetime("window-send-exit", L"NativeThreadWindowSendExit", false, true);
    windowLifetime("window-send-destroy", L"NativeThreadWindowSendDestroy", true, true);
    sendFailureVariants();
    guiThreadState();
    return 0;
}
