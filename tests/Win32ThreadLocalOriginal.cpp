#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <set>
#include <vector>
#include <algorithm>

static const DWORD Marker = 0x55aa;
static thread_local const char* Prefix = "";
using ReadValue2 = void* (WINAPI*)(DWORD);
static ReadValue2 GetValue2 = nullptr;

static void Read(const char* name, DWORD slot)
{
    SetLastError(Marker);
    const auto value = reinterpret_cast<uintptr_t>(TlsGetValue(slot));
    const DWORD error = GetLastError();
    std::printf("%s%s|%016llx|%lu\n", Prefix, name, static_cast<unsigned long long>(value), error);
}

static void Read2(const char* name, DWORD slot)
{
    SetLastError(Marker);
    const auto value = reinterpret_cast<uintptr_t>(GetValue2(slot));
    const DWORD error = GetLastError();
    std::printf("%s%s|%016llx|%lu\n", Prefix, name, static_cast<unsigned long long>(value), error);
}

static void Result(const char* name, BOOL result)
{
    const DWORD error = GetLastError();
    std::printf("%s%s|%d|%lu\n", Prefix, name, result != FALSE, error);
}

static void Set(const char* name, DWORD slot, uintptr_t value)
{
    SetLastError(Marker);
    Result(name, TlsSetValue(slot, reinterpret_cast<void*>(value)));
}

static void Free(const char* name, DWORD slot)
{
    SetLastError(Marker);
    Result(name, TlsFree(slot));
}

struct State
{
    DWORD Slot;
    HANDLE Ready;
    HANDLE Go;
    const char* Prefix;
};

static DWORD WINAPI Worker(void* argument)
{
    const auto state = static_cast<State*>(argument);
    Prefix = state->Prefix;
    Read("worker-initial", state->Slot);
    Read2("get2-worker-initial", state->Slot);
    Set("worker-set", state->Slot, 0x3344);
    Read("worker-value", state->Slot);
    Read2("get2-worker-value", state->Slot);
    SetEvent(state->Ready);
    WaitForSingleObject(state->Go, INFINITE);
    Read("worker-after-free", state->Slot);
    Read2("get2-worker-after-free", state->Slot);
    Set("worker-set-freed", state->Slot, 0x5566);
    Read("worker-freed-value", state->Slot);
    SetEvent(state->Ready);
    WaitForSingleObject(state->Go, INFINITE);
    Read("worker-after-reallocate", state->Slot);
    Read2("get2-worker-after-reallocate", state->Slot);
    Set("worker-set-reallocated", state->Slot, 0x7788);
    Read("worker-reallocated-value", state->Slot);
    SetEvent(state->Ready);
    return 0;
}

static int Exercise(DWORD slot, const char* prefix)
{
    Prefix = prefix;
    Read("initial", slot);
    Read2("get2-initial", slot);
    Set("set-high", slot, static_cast<uintptr_t>(0x1234567887654321ull));
    Read("high-value", slot);
    Read2("get2-high-value", slot);
    Set("set-null", slot, 0);
    Read("null-value", slot);
    Read2("get2-null-value", slot);
    Set("set-main", slot, 0x1122);
    State state = { slot, CreateEventW(nullptr, FALSE, FALSE, nullptr), CreateEventW(nullptr, FALSE, FALSE, nullptr), prefix };
    const HANDLE worker = CreateThread(nullptr, 0, Worker, &state, 0, nullptr);
    if (!worker || !state.Ready || !state.Go) return 2;
    WaitForSingleObject(state.Ready, INFINITE);
    Read("main-after-worker", slot);
    Free("free-with-worker", slot);
    SetEvent(state.Go);
    WaitForSingleObject(state.Ready, INFINITE);
    SetLastError(Marker);
    const DWORD replacement = TlsAlloc();
    const DWORD replacementError = GetLastError();
    std::printf("%sreallocate|%d|%lu\n", Prefix, replacement == slot, replacementError);
    if (replacement == TLS_OUT_OF_INDEXES) return 3;
    SetEvent(state.Go);
    WaitForSingleObject(state.Ready, INFINITE);
    WaitForSingleObject(worker, INFINITE);
    CloseHandle(worker);
    CloseHandle(state.Ready);
    CloseHandle(state.Go);
    Read("main-reallocated", replacement);
    Free("free-reallocated", replacement);
    Free("double-free", replacement);
    Read("read-freed", replacement);
    Read2("get2-read-freed", replacement);
    Set("set-freed", replacement, 0x99);
    Read("freed-value", replacement);
    Read2("get2-freed-value", replacement);
    SetLastError(Marker);
    const DWORD finalSlot = TlsAlloc();
    const DWORD finalError = GetLastError();
    std::printf("%sreallocate-after-write|%d|%lu\n", Prefix, finalSlot == replacement, finalError);
    if (finalSlot == TLS_OUT_OF_INDEXES) return 4;
    Read("reallocated-after-write", finalSlot);
    Read2("get2-reallocated-after-write", finalSlot);
    Free("free-final", finalSlot);
    return 0;
}

int main()
{
    const FARPROC address = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "TlsGetValue2");
    static_assert(sizeof(GetValue2) == sizeof(address), "Thread-local function pointer ABI");
    std::memcpy(&GetValue2, &address, sizeof(address));
    std::printf("get2-available|%d\n", GetValue2 != nullptr);
    if (!GetValue2) return 6;
    SetLastError(Marker);
    const DWORD slot = TlsAlloc();
    const DWORD allocationError = GetLastError();
    std::printf("allocate|%d|%lu\n", slot != TLS_OUT_OF_INDEXES && slot < 1088, allocationError);
    if (slot == TLS_OUT_OF_INDEXES) return 1;
    const int initialResult = Exercise(slot, "");
    if (initialResult != 0) return initialResult;

    for (const DWORD invalid : { 1088ul, 4095ul, 0xfffffffful })
    {
        char name[80];
        std::snprintf(name, sizeof(name), "invalid-read-%lu", invalid);
        Read(name, invalid);
        std::snprintf(name, sizeof(name), "invalid-read2-%lu", invalid);
        Read2(name, invalid);
        std::snprintf(name, sizeof(name), "invalid-set-%lu", invalid);
        Set(name, invalid, 0x1234);
        std::snprintf(name, sizeof(name), "invalid-free-%lu", invalid);
        Free(name, invalid);
    }

    std::vector<DWORD> allocated;
    DWORD exhaustedError = 0;
    bool failed = false, expanded = false, inRange = true;
    for (int attempt = 0; attempt < 1089; ++attempt)
    {
        SetLastError(Marker);
        const DWORD index = TlsAlloc();
        if (index == TLS_OUT_OF_INDEXES)
        {
            exhaustedError = GetLastError();
            failed = true;
            break;
        }
        allocated.push_back(index);
        expanded = expanded || index >= 64;
        inRange = inRange && index < 1088;
    }
    const std::set<DWORD> unique(allocated.begin(), allocated.end());
    std::printf("capacity|%d|%d|%d|%d|%d|%lu\n", allocated.size() >= TLS_MINIMUM_AVAILABLE, expanded,
        unique.size() == allocated.size(), inRange, failed, exhaustedError);
    const auto expansion = std::find_if(allocated.begin(), allocated.end(), [](DWORD index) { return index >= 64; });
    if (expansion == allocated.end()) return 5;
    const int expansionResult = Exercise(*expansion, "expansion-");
    if (expansionResult != 0) return expansionResult;
    allocated.erase(expansion);
    Prefix = "";
    bool freed = true;
    for (const DWORD index : allocated) freed = (TlsFree(index) != FALSE) && freed;
    std::printf("capacity-free|%d\n", freed);
    return 0;
}
