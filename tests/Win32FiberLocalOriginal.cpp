#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
#include <set>
#include <algorithm>
#include <mutex>
#include <string>

static const DWORD Marker = 0x55aa;
static DWORD Slot, MainThread, WorkerThread, OtherSlot, HighSlot;
static LONG CallbackCount;
static int Mode;
struct CallbackRow {
    LONG ordinal;
    uintptr_t value, visible;
    DWORD error;
    bool mainThread, ownerThread;
    int setResult, freeResult, reuse;
};
static std::mutex RowsMutex;
static std::vector<CallbackRow> Rows;

static void NTAPI Cleanup(void* value)
{
    CallbackRow row = {};
    row.ordinal = InterlockedIncrement(&CallbackCount);
    row.value = reinterpret_cast<uintptr_t>(value);
    row.mainThread = GetCurrentThreadId() == MainThread;
    row.ownerThread = GetCurrentThreadId() == (row.value == 0x3344 ? WorkerThread : MainThread);
    SetLastError(Marker);
    row.visible = reinterpret_cast<uintptr_t>(FlsGetValue(Slot));
    row.error = GetLastError();
    row.setResult = row.freeResult = row.reuse = -1;
    if (Mode == 1 && row.ordinal < 3)
        row.setResult = FlsSetValue(Slot, value) != FALSE;
    if (Mode == 2 && row.ordinal == 1) {
        row.freeResult = FlsFree(Slot) != FALSE;
        const DWORD fresh = FlsAlloc(nullptr);
        row.reuse = fresh == Slot;
        if (fresh != FLS_OUT_OF_INDEXES) FlsFree(fresh);
    }
    if (Mode == 3 && row.ordinal == 1) {
        const DWORD fresh = FlsAlloc(nullptr);
        row.reuse = fresh == Slot;
        if (fresh != FLS_OUT_OF_INDEXES) row.freeResult = FlsFree(fresh) != FALSE;
    }
    if (Mode == 4 && row.ordinal == 1) row.freeResult = FlsFree(OtherSlot) != FALSE;
    if ((Mode == 6 || Mode == 7) && row.ordinal == 1)
        row.setResult = FlsSetValue(OtherSlot, reinterpret_cast<void*>(static_cast<uintptr_t>(Mode == 6 ? 0x7788 : 0x5566))) != FALSE;
    if (Mode == 5 && row.ordinal == 1) {
        OtherSlot = FlsAlloc(Cleanup);
        row.reuse = OtherSlot == Slot;
        if (OtherSlot != FLS_OUT_OF_INDEXES) row.setResult = FlsSetValue(OtherSlot, reinterpret_cast<void*>(0x5566)) != FALSE;
    }
    if ((Mode == 8 || Mode == 10 || Mode == 11) && row.ordinal == 1) {
        const DWORD fresh = FlsAlloc(Cleanup);
        row.reuse = fresh == OtherSlot;
        OtherSlot = fresh;
        if (fresh != FLS_OUT_OF_INDEXES) row.setResult = FlsSetValue(fresh, reinterpret_cast<void*>(0x5566)) != FALSE;
    }
    if (Mode == 9 && row.ordinal == 1) {
        row.freeResult = FlsFree(OtherSlot) != FALSE;
        const DWORD fresh = FlsAlloc(Cleanup);
        row.reuse = fresh == OtherSlot;
        OtherSlot = fresh;
        if (fresh != FLS_OUT_OF_INDEXES) row.setResult = FlsSetValue(fresh, reinterpret_cast<void*>(0x7788)) != FALSE;
    }
    std::lock_guard<std::mutex> lock(RowsMutex);
    Rows.push_back(row);
}

static void Dump(const char* prefix, bool sortValues = false)
{
    std::lock_guard<std::mutex> lock(RowsMutex);
    if (sortValues) std::sort(Rows.begin(), Rows.end(), [](const CallbackRow& a, const CallbackRow& b) { return a.value < b.value; });
    std::printf("%s-count|%zu\n", prefix, Rows.size());
    for (size_t at = 0; at < Rows.size(); ++at) {
        const auto& row = Rows[at];
        std::printf("%s-%zu|%016llx|%016llx|%lu|%d|%d|%d|%d|%d\n", prefix, at,
            static_cast<unsigned long long>(row.value), static_cast<unsigned long long>(row.visible),
            row.error, row.mainThread, row.ownerThread, row.setResult, row.freeResult, row.reuse);
    }
    Rows.clear();
}
static void Read(const char* name, DWORD slot)
{
    SetLastError(Marker);
    const auto value = reinterpret_cast<uintptr_t>(FlsGetValue(slot));
    const DWORD error = GetLastError();
    std::printf("%s|%016llx|%lu\n", name, static_cast<unsigned long long>(value), error);
}
static void Set(const char* name, DWORD slot, uintptr_t value)
{
    SetLastError(Marker);
    const BOOL result = FlsSetValue(slot, reinterpret_cast<void*>(value));
    const DWORD error = GetLastError();
    std::printf("%s|%d|%lu\n", name, result != FALSE, error);
}
static void Free(const char* name, DWORD slot)
{
    SetLastError(Marker);
    const BOOL result = FlsFree(slot);
    const DWORD error = GetLastError();
    std::printf("%s|%d|%lu\n", name, result != FALSE, error);
}
static DWORD Allocate(const char* name, PFLS_CALLBACK_FUNCTION callback)
{
    SetLastError(Marker);
    const DWORD slot = FlsAlloc(callback);
    const DWORD error = GetLastError();
    std::printf("%s|%d|%lu\n", name, slot != FLS_OUT_OF_INDEXES, error);
    return slot;
}
struct WorkerState { HANDLE ready, go; bool wait, explicitExit; };
static DWORD WINAPI Worker(void* argument)
{
    auto& state = *static_cast<WorkerState*>(argument);
    WorkerThread = GetCurrentThreadId();
    Read("worker-initial", Slot);
    Set("worker-set", Slot, 0x3344);
    if (Mode == 6 || Mode == 9) Set("worker-other-set", OtherSlot, 0x5566);
    if (Mode == 8 || Mode == 10 || Mode == 11) Free("worker-gap-free", OtherSlot);
    SetEvent(state.ready);
    if (state.wait) {
        WaitForSingleObject(state.go, INFINITE);
        Read("worker-after-free", Slot);
        Set("worker-set-freed", Slot, 0x5566);
    }
    if (state.explicitExit) ExitThread(0);
    return 0;
}
static DWORD WINAPI FreeWorker(void*)
{
    WorkerThread = GetCurrentThreadId();
    Read("worker-initial", Slot);
    Set("worker-set", Slot, 0x3344);
    Free("isolated-free", Slot);
    return 0;
}
static void ExitCase(const char* label, bool explicitExit, int mode)
{
    CallbackCount = 0;
    Mode = mode;
    Slot = FlsAlloc(Cleanup);
    if (Mode == 6 || Mode == 7 || Mode == 9) OtherSlot = FlsAlloc(Cleanup);
    if (Mode == 8 || Mode == 10) {
        OtherSlot = FlsAlloc(nullptr);
        HighSlot = FlsAlloc(Cleanup);
    }
    if (Mode == 11) OtherSlot = FlsAlloc(nullptr);
    std::vector<DWORD> extra;
    if (Mode == 10) {
        DWORD index;
        while ((index = FlsAlloc(nullptr)) != FLS_OUT_OF_INDEXES) extra.push_back(index);
        std::printf("exit-capacity-filled|%d\n", extra.size() >= 128);
    }
    WorkerState state = { CreateEventW(nullptr, FALSE, FALSE, nullptr), nullptr, false, explicitExit };
    const HANDLE worker = CreateThread(nullptr, 0, Worker, &state, 0, nullptr);
    WaitForSingleObject(state.ready, INFINITE);
    WaitForSingleObject(worker, INFINITE);
    Dump(label);
    CloseHandle(worker);
    CloseHandle(state.ready);
    FlsFree(Slot);
    Dump("exit-post-free");
    if (Mode == 6 || Mode == 7 || Mode == 8 || Mode == 9 || Mode == 10 || Mode == 11) {
        Free("exit-other-free", OtherSlot);
        Dump("exit-other-post-free");
    }
    if (Mode == 8 || Mode == 10) Free("exit-high-free", HighSlot);
    if (Mode == 10) {
        bool freed = true;
        for (DWORD index : extra) freed = (FlsFree(index) != FALSE) && freed;
        std::printf("exit-capacity-free|%d\n", freed);
    }
}
int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    MainThread = GetCurrentThreadId();
    if (argc > 1)
    {
        const std::string name = argv[1];
        Mode = 4;
        if (name == "gap-full-exit") Mode = 10;
        else if (name == "tail-gap-exit") Mode = 11;
        else if (name.find("rearm") != std::string::npos) Mode = 1;
        else if (name.find("self") != std::string::npos) Mode = 2;
        else if (name.find("allocate") != std::string::npos) Mode = 3;
        else if (name.find("create") != std::string::npos) Mode = 5;
        else if (name.find("overwrite") != std::string::npos) Mode = 6;
        else if (name.find("fill") != std::string::npos) Mode = 7;
        else if (name.find("gap") != std::string::npos) Mode = 8;
        else if (name.find("replace") != std::string::npos) Mode = 9;
        else if (name.find("cross") != std::string::npos) Mode = 0;
        if (Mode == 4) OtherSlot = FlsAlloc(nullptr);
        std::printf("isolated-start|%s\n", argv[1]);
        if (name == "reuse-order") {
            for (unsigned flags = 0; flags < 8; ++flags) {
                DWORD low = FlsAlloc((flags & 1) ? Cleanup : nullptr);
                DWORD hole = FlsAlloc((flags & 2) ? Cleanup : nullptr);
                DWORD high = FlsAlloc(Cleanup);
                BOOL released = FlsFree(hole);
                DWORD fresh = FlsAlloc((flags & 4) ? Cleanup : nullptr);
                std::printf("allocation-hole|%u|%d|%d|%d|%d\n", flags, released != 0,
                    fresh != FLS_OUT_OF_INDEXES, fresh == hole, fresh > high);
                FlsFree(low); FlsFree(high); FlsFree(fresh);
            }
            std::printf("isolated-completed|%s\n", argv[1]);
            return 0;
        }
        if (name.compare(0, 14, "capacity-kind-") == 0) {
            int kind = std::atoi(argv[1] + 14);
            std::vector<DWORD> slots;
            DWORD index;
            PFLS_CALLBACK_FUNCTION function = (kind & 1) ? Cleanup : nullptr;
            while ((index = FlsAlloc(function)) != FLS_OUT_OF_INDEXES) slots.push_back(index);
            if (slots.size() < 128) return 7;
            BOOL freed = FALSE;
            if (kind & 2) { std::thread worker([&]() { freed = FlsFree(slots[8]); }); worker.join(); }
            else freed = FlsFree(slots[8]);
            SetLastError(Marker);
            DWORD fresh = FlsAlloc(function), error = GetLastError();
            std::printf("capacity-kind|%d|%d|%d|%lu\n", freed, fresh != FLS_OUT_OF_INDEXES,
                fresh == slots[8], error);
            if (fresh != FLS_OUT_OF_INDEXES) FlsFree(fresh);
            for (size_t at = 0; at < slots.size(); ++at) if (at != 8) FlsFree(slots[at]);
            std::printf("isolated-completed|%s\n", argv[1]);
            return 0;
        }
        if (name == "reuse-cursor") {
            DWORD slots[6];
            for (DWORD& index : slots) index = FlsAlloc(nullptr);
            FlsFree(slots[1]); FlsFree(slots[4]); FlsFree(slots[5]);
            DWORD first = FlsAlloc(nullptr), second = FlsAlloc(nullptr), third = FlsAlloc(nullptr);
            std::printf("cursor-reuse|%d|%d|%d\n", first == slots[1], second == slots[4], third == slots[5]);
            FlsFree(first);
            DWORD higher = FlsAlloc(nullptr);
            std::printf("cursor-skip-hole|%d|%d\n", higher != FLS_OUT_OF_INDEXES, higher > slots[5]);
            FlsFree(third);
            DWORD last = FlsAlloc(nullptr);
            std::printf("cursor-skip-older|%d|%d\n", last != FLS_OUT_OF_INDEXES, last > higher);
            FlsFree(last);
            DWORD reset = FlsAlloc(nullptr);
            std::printf("cursor-reset|%d|%d\n", reset != FLS_OUT_OF_INDEXES, reset == slots[1]);
            std::printf("cursor-indices|%lu|%lu|%lu|%lu|%lu|%lu\n", first - slots[0], second - slots[0],
                third - slots[0], higher - slots[0], last - slots[0], reset - slots[0]);
            FlsFree(reset); FlsFree(second); FlsFree(higher);
            FlsFree(slots[0]); FlsFree(slots[2]); FlsFree(slots[3]);
            std::printf("isolated-completed|%s\n", argv[1]);
            return 0;
        }
        if (name == "reuse-single-capacity") {
            std::vector<DWORD> slots;
            DWORD index;
            while ((index = FlsAlloc(nullptr)) != FLS_OUT_OF_INDEXES) slots.push_back(index);
            if (slots.size() < 128) return 7;
            FlsFree(slots[8]);
            DWORD fresh = FlsAlloc(nullptr);
            std::printf("single-capacity-hole|%d|%d\n", fresh != FLS_OUT_OF_INDEXES, fresh == slots[8]);
            if (fresh != FLS_OUT_OF_INDEXES) FlsFree(fresh);
            FlsFree(slots[16]);
            fresh = FlsAlloc(nullptr);
            std::printf("single-capacity-two|%d|%d|%d\n", fresh != FLS_OUT_OF_INDEXES,
                fresh == slots[8], fresh == slots[16]);
            if (fresh != FLS_OUT_OF_INDEXES) FlsFree(fresh);
            FlsFree(slots.back());
            fresh = FlsAlloc(nullptr);
            std::printf("single-capacity-reset|%d|%d|%d|%d\n", fresh != FLS_OUT_OF_INDEXES,
                fresh == slots[8], fresh == slots[16], fresh == slots.back());
            if (fresh != FLS_OUT_OF_INDEXES) FlsFree(fresh);
            for (size_t at = 0; at < slots.size(); ++at)
                if (at != 8 && at != 16 && at + 1 != slots.size()) FlsFree(slots[at]);
            std::printf("isolated-completed|%s\n", argv[1]);
            return 0;
        }
        if (name == "reuse-buckets") {
            std::vector<DWORD> slots;
            for (unsigned at = 0; at < 192; ++at) slots.push_back(FlsAlloc(nullptr));
            const unsigned holes[] = { 2, 8, 18, 30, 50, 90, 150, 190 };
            for (unsigned hole : holes) FlsFree(slots[hole]);
            for (unsigned at = 0; at < 12; ++at) {
                DWORD fresh = FlsAlloc(nullptr);
                std::printf("bucket-reuse|%u|%lu\n", at, fresh - slots[0]);
                slots.push_back(fresh);
            }
            std::vector<DWORD> live;
            for (size_t at = 0; at < slots.size(); ++at) {
                bool released = false;
                for (unsigned hole : holes) if (at == hole) released = true;
                if (!released) live.push_back(slots[at]);
            }
            bool freed = true;
            for (DWORD index : live) freed = (FlsFree(index) != FALSE) && freed;
            std::printf("bucket-reuse-free|%d\n", freed);
            std::printf("isolated-completed|%s\n", argv[1]);
            return 0;
        }
        if (name == "reuse-capacity") {
            std::vector<DWORD> slots;
            DWORD index;
            while ((index = FlsAlloc(nullptr)) != FLS_OUT_OF_INDEXES) slots.push_back(index);
            if (slots.size() < 128) return 7;
            DWORD holes[] = { slots[8], slots[16], slots.back() };
            for (DWORD hole : holes) FlsFree(hole);
            for (unsigned at = 0; at < 3; ++at) {
                DWORD fresh = FlsAlloc(nullptr);
                std::printf("capacity-reuse|%u|%d|%d|%d|%d\n", at,
                    fresh != FLS_OUT_OF_INDEXES, fresh == holes[0], fresh == holes[1], fresh == holes[2]);
            }
            bool freed = true;
            for (DWORD occupied : slots) freed = (FlsFree(occupied) != FALSE) && freed;
            std::printf("capacity-reuse-free|%d\n", freed);
            std::printf("isolated-completed|%s\n", argv[1]);
            return 0;
        }
        if (name == "cross-free" || name == "rearm-cross-free")
        {
            Slot = FlsAlloc(Cleanup);
            FlsSetValue(Slot, reinterpret_cast<void*>(0x1122));
            HANDLE worker = CreateThread(nullptr, 0, FreeWorker, nullptr, 0, nullptr);
            if (!worker || WaitForSingleObject(worker, 5000) != WAIT_OBJECT_0) return 4;
            CloseHandle(worker);
            Dump("isolated-callback");
        }
        else if (name.find("exit") != std::string::npos) ExitCase("isolated-exit", false, Mode);
        else
        {
            CallbackCount = 0;
            Slot = FlsAlloc(Cleanup);
            FlsSetValue(Slot, reinterpret_cast<void*>(0x1122));
            Free("isolated-free", Slot);
            Dump("isolated-callback");
        }
        std::printf("isolated-completed|%s\n", argv[1]);
        return 0;
    }
    Slot = Allocate("allocate-null", nullptr);
    if (Slot == FLS_OUT_OF_INDEXES) return 1;
    Read("initial", Slot);
    Set("set-high", Slot, static_cast<uintptr_t>(0x1234567887654321ull));
    Read("read-high", Slot);
    Set("set-null", Slot, 0);
    Read("read-null", Slot);
    Free("free-null", Slot);
    Read("read-freed", Slot);
    Set("set-freed", Slot, 0x7788);
    Free("double-free", Slot);
    const DWORD replacement = Allocate("reallocate", nullptr);
    std::printf("reallocate-same|%d\n", replacement == Slot);
    Read("reallocated-value", replacement);
    FlsFree(replacement);
    for (const DWORD invalid : { 4080ul, 4081ul, 4095ul, 4096ul, 0xfffffffful }) {
        char name[80];
        std::snprintf(name, sizeof(name), "invalid-read-%lu", invalid); Read(name, invalid);
        std::snprintf(name, sizeof(name), "invalid-set-%lu", invalid); Set(name, invalid, 0x1234);
        std::snprintf(name, sizeof(name), "invalid-free-%lu", invalid); Free(name, invalid);
    }
    Read("sparse-initial", 4000);
    Set("sparse-set", 4000, 0x6a7b);
    Read("sparse-read", 4000);
    Free("sparse-free-unallocated", 4000);
    Read("highest-initial", 4079);
    Set("highest-set", 4079, 0x6a7b);
    Read("highest-read", 4079);
    Set("highest-clear", 4079, 0);
    Mode = 0; CallbackCount = 0;
    Slot = Allocate("allocate-callback", Cleanup);
    Set("main-set", Slot, 0x1122);
    WorkerState state = { CreateEventW(nullptr, FALSE, FALSE, nullptr), CreateEventW(nullptr, FALSE, FALSE, nullptr), true, false };
    const HANDLE worker = CreateThread(nullptr, 0, Worker, &state, 0, nullptr);
    WaitForSingleObject(state.ready, INFINITE);
    Read("main-isolated", Slot);
    Free("free-live-threads", Slot);
    Dump("free-live-callback", true);
    SetEvent(state.go);
    WaitForSingleObject(worker, INFINITE);
    Dump("free-live-exited");
    CloseHandle(worker); CloseHandle(state.ready); CloseHandle(state.go);
    ExitCase("normal-exit", false, 0);
    ExitCase("explicit-exit", true, 0);
    ExitCase("rearm-exit", false, 1);
    Mode = 1; CallbackCount = 0;
    Slot = FlsAlloc(Cleanup);
    FlsSetValue(Slot, reinterpret_cast<void*>(0x1122));
    Free("rearm-free", Slot);
    Dump("rearm-free-callback");
    Read("rearm-free-value", Slot);
    Mode = 0; CallbackCount = 0;
    Slot = FlsAlloc(Cleanup);
    FlsSetValue(Slot, reinterpret_cast<void*>(0x1122));
    FlsSetValue(Slot, nullptr);
    Free("cleared-free", Slot);
    Dump("cleared-callback");
    std::vector<DWORD> allocated;
    DWORD exhaustedError = 0;
    bool failed = false, expanded = false, inRange = true;
    for (int attempt = 0; attempt < 5000; ++attempt) {
        SetLastError(Marker);
        const DWORD index = FlsAlloc(nullptr);
        if (index == FLS_OUT_OF_INDEXES) { exhaustedError = GetLastError(); failed = true; break; }
        allocated.push_back(index);
        expanded = expanded || index >= 128;
        inRange = inRange && index < 4096;
    }
    const std::set<DWORD> unique(allocated.begin(), allocated.end());
    std::printf("capacity|%d|%d|%d|%d|%d|%lu\n", allocated.size() >= 128, expanded,
        unique.size() == allocated.size(), inRange, failed, exhaustedError);
    if (!allocated.empty()) {
        Read("capacity-high-initial", allocated.back());
        Set("capacity-high-set", allocated.back(), 0x6789);
        Read("capacity-high-read", allocated.back());
        Set("capacity-high-clear", allocated.back(), 0);
    }
    const DWORD highest = allocated.empty() ? 0 : *std::max_element(allocated.begin(), allocated.end());
    std::printf("capacity-upper-bound|%lu\n", highest + 1);
    bool freed = true;
    for (const DWORD index : allocated) freed = (FlsFree(index) != FALSE) && freed;
    std::printf("capacity-free|%d\n", freed);
    return 0;
}
