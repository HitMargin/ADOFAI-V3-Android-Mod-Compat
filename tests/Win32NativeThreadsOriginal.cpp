#include <windows.h>
#include <objbase.h>
#include <atomic>
#include <cstdio>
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
    DWORD cookie = 0;
    result = CoRegisterClassObject(classId, factory, CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE, &cookie);
    std::printf("%s-register|%08lX|%d|%ld\n", label, static_cast<unsigned long>(result), cookie != 0, factory->Count());
    CoUninitialize();
    apartment(label, "one-uninitialize");
    if (balanced) {
        CoUninitialize();
        apartment(label, "two-uninitialize");
    }
}

static void run(const char *label, DWORD mode, bool balanced) {
    // An abandoned registration can remain owned by COM until process exit.
    // Keep its native vtable and storage valid for the complete process lifetime.
    auto *factory = new Factory();
    DWORD id = 0;
    std::thread([&] { worker(label, mode, balanced, factory, &id); }).join();
    std::printf("%s-after-exit|%ld|%d\n", label, factory->Count(),
        factory->Count() == 1 && factory->lastRelease.load() == id);
    apartment(label, "main-after-exit");
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    apartment("main", "initial");
    run("sta-balanced", COINIT_APARTMENTTHREADED, true);
    run("mta-balanced", COINIT_MULTITHREADED, true);
    run("sta-abandoned", COINIT_APARTMENTTHREADED, false);
    run("mta-abandoned", COINIT_MULTITHREADED, false);
    return 0;
}
