#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

static const DWORD Marker = 0x55aa;
static DWORD Slot;
struct CleanupRow { bool fiber; uintptr_t data, value, visible; DWORD error; };
static std::vector<CleanupRow> Cleanups;

static uintptr_t Data()
{
    return IsThreadAFiber() ? reinterpret_cast<uintptr_t>(GetFiberData()) : 0;
}

static void NTAPI Cleanup(void* value)
{
    CleanupRow row = {};
    row.fiber = IsThreadAFiber() != FALSE;
    row.data = Data();
    row.value = reinterpret_cast<uintptr_t>(value);
    SetLastError(Marker);
    row.visible = reinterpret_cast<uintptr_t>(FlsGetValue(Slot));
    row.error = GetLastError();
    Cleanups.push_back(row);
}

static void State(const std::string& name)
{
    SetLastError(Marker);
    const bool fiber = IsThreadAFiber() != FALSE;
    const uintptr_t data = Data();
    const DWORD error = GetLastError();
    const uintptr_t value = reinterpret_cast<uintptr_t>(FlsGetValue(Slot));
    const DWORD valueError = GetLastError();
    std::printf("%s|%d|%lu|%016llx|%016llx|%lu|%zu\n", name.c_str(), fiber,
        static_cast<unsigned long>(error), static_cast<unsigned long long>(data),
        static_cast<unsigned long long>(value), static_cast<unsigned long>(valueError), Cleanups.size());
}

static void Convert(const std::string& name, uintptr_t data, DWORD flags, bool extended)
{
    SetLastError(Marker);
    void* handle = extended ? ConvertThreadToFiberEx(reinterpret_cast<void*>(data), flags) :
        ConvertThreadToFiber(reinterpret_cast<void*>(data));
    const DWORD error = GetLastError();
    const bool fiber = IsThreadAFiber() != FALSE;
    const uintptr_t currentData = Data();
    const uintptr_t value = reinterpret_cast<uintptr_t>(FlsGetValue(Slot));
    std::printf("%s|%d|%lu|%d|%016llx|%016llx|%d\n", name.c_str(), handle != nullptr,
        static_cast<unsigned long>(error), fiber, static_cast<unsigned long long>(currentData),
        static_cast<unsigned long long>(value), handle == nullptr || *static_cast<void**>(handle) == reinterpret_cast<void*>(data));
}

static void Back(const std::string& name)
{
    SetLastError(Marker);
    const bool result = ConvertFiberToThread() != FALSE;
    const DWORD error = GetLastError();
    const bool fiber = IsThreadAFiber() != FALSE;
    const uintptr_t data = Data();
    const uintptr_t value = reinterpret_cast<uintptr_t>(FlsGetValue(Slot));
    std::printf("%s|%d|%lu|%d|%016llx|%016llx|%zu\n", name.c_str(), result,
        static_cast<unsigned long>(error), fiber, static_cast<unsigned long long>(data),
        static_cast<unsigned long long>(value), Cleanups.size());
}

struct RawThreadState { bool fiber; uintptr_t data, value; DWORD error, valueError; };
static DWORD WINAPI RawWorker(void* argument)
{
    auto& row = *static_cast<RawThreadState*>(argument);
    SetLastError(Marker);
    row.fiber = IsThreadAFiber() != FALSE;
    row.data = Data();
    row.error = GetLastError();
    row.value = reinterpret_cast<uintptr_t>(FlsGetValue(Slot));
    row.valueError = GetLastError();
    return 0;
}

static void Worker(bool convertBack)
{
    const std::string name = convertBack ? "worker-back" : "worker-fiber";
    State(name + "-initial");
    FlsSetValue(Slot, reinterpret_cast<void*>(0x5566));
    Convert(name + "-convert", 0x7788, FIBER_FLAG_FLOAT_SWITCH, true);
    State(name + "-converted");
    if (convertBack) Back(name + "-back");
    State(name + "-return");
}

int main()
{
    Slot = FlsAlloc(Cleanup);
    if (Slot == FLS_OUT_OF_INDEXES) return 2;
    State("initial");
    Back("initial-back");
    FlsSetValue(Slot, reinterpret_cast<void*>(0x3344));
    Convert("plain", 0x1122, 0, false);
    State("plain-state");
    Convert("plain-repeat", 0x9988, 0, false);
    Back("plain-back");
    State("plain-returned");
    Back("plain-back-repeat");
    const DWORD flags[] = { 0, 1, 2, 3, 0x80000000u, 0xffffffffu };
    for (DWORD flag : flags)
    {
        const std::string name = "flags-" + std::to_string(flag);
        Convert(name, 0x2233, flag, true);
        State(name + "-state");
        if (IsThreadAFiber())
        {
            Convert(name + "-plain-repeat", 0x4455, 0, false);
            for (DWORD repeat : flags)
                Convert(name + "-repeat-" + std::to_string(repeat), 0x6677, repeat, true);
        }
        Back(name + "-back");
        State(name + "-returned");
    }
    Convert("null-data", 0, 0, true);
    Back("null-data-back");
    Convert("wide-data", static_cast<uintptr_t>(0x1234567887654321ull), 1, true);
    Back("wide-data-back");
    RawThreadState raw = {};
    HANDLE rawThread = CreateThread(nullptr, 0, RawWorker, &raw, 0, nullptr);
    if (!rawThread || WaitForSingleObject(rawThread, 5000) != WAIT_OBJECT_0) return 3;
    CloseHandle(rawThread);
    std::printf("raw-worker-initial|%d|%lu|%016llx|%016llx|%lu|%zu\n", raw.fiber,
        static_cast<unsigned long>(raw.error), static_cast<unsigned long long>(raw.data),
        static_cast<unsigned long long>(raw.value), static_cast<unsigned long>(raw.valueError), Cleanups.size());
    Convert("main-before-workers", 0x1122, 0, false);
    std::thread first(Worker, true);
    first.join();
    State("main-after-worker-back");
    std::thread second(Worker, false);
    second.join();
    State("main-after-worker-fiber");
    Back("main-final-back");
    State("main-final-thread");
    FlsFree(Slot);
    for (size_t index = 0; index < Cleanups.size(); ++index)
    {
        const CleanupRow& row = Cleanups[index];
        std::printf("cleanup-%zu|%d|%016llx|%016llx|%016llx|%lu\n", index, row.fiber,
            static_cast<unsigned long long>(row.data), static_cast<unsigned long long>(row.value),
            static_cast<unsigned long long>(row.visible), static_cast<unsigned long>(row.error));
    }
    return 0;
}
