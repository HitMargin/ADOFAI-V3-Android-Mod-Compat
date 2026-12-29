#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cwchar>
#include <initializer_list>
#include <string>

static const DWORD sentinel = 0x1234;
static std::wstring name(const wchar_t* suffix) {
    return L"AdoFai.Win32.Sync." + std::to_wstring(GetCurrentProcessId()) + L"." + suffix;
}
static std::string narrow(const std::wstring& value) {
    std::string result;
    for (wchar_t item : value) result.push_back(static_cast<char>(item));
    return result;
}
static void handle(const char* label, HANDLE value) {
    DWORD error = GetLastError();
    std::printf("%s|%d|%lu\n", label, value != nullptr, error);
    if (value) CloseHandle(value);
}
static void result(const char* label, BOOL value) {
    std::printf("%s|%d|%lu\n", label, value != 0, GetLastError());
}
static void eventLifecycle() {
    std::wstring key = name(L"Event");
    SetLastError(sentinel);
    HANDLE first = CreateEventW(nullptr, TRUE, FALSE, key.c_str());
    DWORD created = GetLastError();
    SetLastError(sentinel);
    HANDLE second = CreateEventA(nullptr, FALSE, TRUE, narrow(key).c_str());
    DWORD existed = GetLastError();
    std::printf("event-create|%d|%lu|%d|%lu|%lu\n", first != nullptr, created, second != nullptr, existed,
        WaitForSingleObject(first, 0));
    SetLastError(sentinel);
    HANDLE opened = OpenEventW(EVENT_ALL_ACCESS, FALSE, key.c_str());
    DWORD openError = GetLastError();
    SetEvent(opened);
    std::printf("event-open|%d|%lu|%lu|%lu\n", opened != nullptr, openError,
        WaitForSingleObject(first, 0), WaitForSingleObject(second, 0));
    HANDLE duplicates[] = {first, second};
    SetLastError(sentinel);
    DWORD all = WaitForMultipleObjects(2, duplicates, TRUE, 0);
    DWORD allError = GetLastError();
    DWORD any = WaitForMultipleObjects(2, duplicates, FALSE, 0);
    std::printf("event-alias-wait|%lu|%lu|%lu\n", all, allError, any);
    SetLastError(sentinel); handle("event-wrong-kind", CreateMutexW(nullptr, FALSE, key.c_str()));
    SetLastError(sentinel); handle("event-open-wrong-kind", OpenSemaphoreW(SEMAPHORE_ALL_ACCESS, FALSE, key.c_str()));
    std::wstring changed = key; changed[0] = L'a';
    SetLastError(sentinel); handle("event-case", OpenEventW(EVENT_ALL_ACCESS, FALSE, changed.c_str()));
    CloseHandle(second); CloseHandle(first);
    ResetEvent(opened);
    SetLastError(sentinel); HANDLE surviving = OpenEventA(EVENT_ALL_ACCESS, TRUE, narrow(key).c_str());
    std::printf("event-surviving|%d|%lu|%lu\n", surviving != nullptr, GetLastError(), WaitForSingleObject(surviving, 0));
    CloseHandle(opened); CloseHandle(surviving);
    SetLastError(sentinel); handle("event-gone", OpenEventW(EVENT_ALL_ACCESS, FALSE, key.c_str()));
    SetLastError(sentinel); handle("event-recreated", CreateEventW(nullptr, FALSE, FALSE, key.c_str()));
}
static void accessRights() {
    std::wstring key = name(L"Rights");
    HANDLE event = CreateEventW(nullptr, TRUE, TRUE, key.c_str());
    for (DWORD access : std::initializer_list<DWORD>{0u, 1u, 2u, SYNCHRONIZE, EVENT_ALL_ACCESS, GENERIC_READ, GENERIC_WRITE, GENERIC_ALL, 0x8000u, 0xffffffffu}) {
        char label[96];
        SetLastError(sentinel); HANDLE opened = OpenEventW(access, FALSE, key.c_str());
        DWORD openError = GetLastError();
        SetLastError(sentinel); BOOL set = SetEvent(opened); DWORD setError = GetLastError();
        SetLastError(sentinel); DWORD wait = WaitForSingleObject(opened, 0); DWORD waitError = GetLastError();
        sprintf_s(label, "event-rights-%lu", access);
        std::printf("%s|%d|%lu|%d|%lu|%lu|%lu\n", label, opened != nullptr, openError, set != 0, setError, wait, waitError);
        if (opened) CloseHandle(opened);
    }
    CloseHandle(event);
    for (DWORD flags : {0u, 1u, 2u, 3u, 4u, 0xffffffffu}) {
        SetLastError(sentinel);
        HANDLE value = CreateEventExW(nullptr, nullptr, flags, EVENT_ALL_ACCESS);
        DWORD error = GetLastError();
        DWORD first = value ? WaitForSingleObject(value, 0) : WAIT_FAILED;
        DWORD second = value ? WaitForSingleObject(value, 0) : WAIT_FAILED;
        std::printf("event-ex-%lu|%d|%lu|%lu|%lu\n", flags, value != nullptr, error, first, second);
        if (value) CloseHandle(value);
    }
    for (const wchar_t* value : {static_cast<const wchar_t*>(nullptr), L"", L"Folder\\Leaf", L"Global\\", L"Local\\"}) {
        static unsigned index = 0;
        char label[96]; sprintf_s(label, "event-name-%u", index++);
        SetLastError(sentinel); handle(label, CreateEventW(nullptr, FALSE, FALSE, value));
        sprintf_s(label, "event-open-name-%u", index - 1);
        SetLastError(sentinel); handle(label, OpenEventW(EVENT_ALL_ACCESS, FALSE, value));
    }
    std::wstring longName(261, L'Q');
    SetLastError(sentinel); handle("event-long-name", CreateEventW(nullptr, FALSE, FALSE, longName.c_str()));
    SetLastError(sentinel); handle("event-open-long-name", OpenEventW(EVENT_ALL_ACCESS, FALSE, longName.c_str()));
    std::wstring local = L"Local\\" + name(L"Namespace"), plain = name(L"Namespace"), global = L"Global\\" + plain;
    HANDLE value = CreateEventW(nullptr, FALSE, FALSE, local.c_str());
    SetLastError(sentinel); handle("event-local-alias", OpenEventW(EVENT_ALL_ACCESS, FALSE, plain.c_str()));
    SetLastError(sentinel); handle("event-global-distinct", OpenEventW(EVENT_ALL_ACCESS, FALSE, global.c_str()));
    CloseHandle(value);
}
static void extendedRights() {
    for (unsigned kind = 1; kind <= 3; ++kind) {
        for (DWORD access : std::initializer_list<DWORD>{0u, 1u, 2u, SYNCHRONIZE, GENERIC_READ, GENERIC_WRITE, GENERIC_EXECUTE, MAXIMUM_ALLOWED, 0x8000u}) {
            SetLastError(sentinel);
            HANDLE value = kind == 1 ? CreateEventExW(nullptr, nullptr, 2, access) : kind == 2 ?
                CreateSemaphoreExW(nullptr, 1, 2, nullptr, 0, access) : CreateMutexExW(nullptr, nullptr, 0, access);
            DWORD createError = GetLastError();
            SetLastError(sentinel);
            BOOL changed = kind == 1 ? SetEvent(value) : kind == 2 ? ReleaseSemaphore(value, 1, nullptr) : ReleaseMutex(value);
            DWORD changeError = GetLastError();
            SetLastError(sentinel); DWORD waited = WaitForSingleObject(value, 0); DWORD waitError = GetLastError();
            std::printf("create-rights-%u-%lu|%d|%lu|%d|%lu|%lu|%lu\n", kind, access, value != nullptr, createError,
                changed != 0, changeError, waited, waitError);
            if (value) { if (kind == 3 && waited == WAIT_OBJECT_0) ReleaseMutex(value); CloseHandle(value); }
        }
    }
    for (unsigned kind = 1; kind <= 3; ++kind) {
        std::wstring key = name((L"CreateExisting" + std::to_wstring(kind)).c_str());
        HANDLE first = kind == 1 ? CreateEventW(nullptr, TRUE, TRUE, key.c_str()) : kind == 2 ?
            CreateSemaphoreW(nullptr, 0, 8, key.c_str()) : CreateMutexW(nullptr, FALSE, key.c_str());
        for (DWORD access : std::initializer_list<DWORD>{0u, 0x8000u, 0x100000u}) {
            SetLastError(sentinel);
            HANDLE value = kind == 1 ? CreateEventExW(nullptr, key.c_str(), 0, access) : kind == 2 ?
                CreateSemaphoreExW(nullptr, 1, 2, key.c_str(), 0, access) : CreateMutexExW(nullptr, key.c_str(), 1, access);
            std::printf("create-existing-rights-%u-%lu|%d|%lu\n", kind, access, value != nullptr, GetLastError());
            if (value) CloseHandle(value);
        }
        CloseHandle(first);
    }
    std::wstring mutexKey = name(L"MutexSynchronize");
    HANDLE mutex = CreateMutexW(nullptr, FALSE, mutexKey.c_str());
    HANDLE opened = OpenMutexW(SYNCHRONIZE, FALSE, mutexKey.c_str());
    DWORD acquired = WaitForSingleObject(opened, 0);
    SetLastError(sentinel); BOOL released = ReleaseMutex(opened); DWORD releaseError = GetLastError();
    std::printf("mutex-synchronize-release|%d|%lu|%d|%lu\n", opened != nullptr, acquired, released != 0, releaseError);
    CloseHandle(opened); CloseHandle(mutex);
    for (unsigned kind = 2; kind <= 3; ++kind) {
        std::wstring key = name(kind == 2 ? L"SemaphoreRights" : L"MutexRights");
        HANDLE first = kind == 2 ? CreateSemaphoreW(nullptr, 0, 8, key.c_str()) : CreateMutexW(nullptr, FALSE, key.c_str());
        for (DWORD access : std::initializer_list<DWORD>{0u, 1u, 2u, SYNCHRONIZE, GENERIC_READ, GENERIC_WRITE, GENERIC_EXECUTE, MAXIMUM_ALLOWED, 0x8000u}) {
            SetLastError(sentinel);
            HANDLE value = kind == 2 ? OpenSemaphoreW(access, FALSE, key.c_str()) : OpenMutexW(access, FALSE, key.c_str());
            DWORD openError = GetLastError();
            SetLastError(sentinel);
            BOOL changed = kind == 2 ? ReleaseSemaphore(value, 1, nullptr) : ReleaseMutex(value);
            DWORD changeError = GetLastError();
            SetLastError(sentinel); DWORD waited = WaitForSingleObject(value, 0); DWORD waitError = GetLastError();
            std::printf("open-rights-%u-%lu|%d|%lu|%d|%lu|%lu|%lu\n", kind, access, value != nullptr, openError,
                changed != 0, changeError, waited, waitError);
            if (kind == 2) { while (WaitForSingleObject(first, 0) == WAIT_OBJECT_0) {} }
            else if (waited == WAIT_OBJECT_0) ReleaseMutex(first);
            if (value) CloseHandle(value);
        }
        CloseHandle(first);
    }
}
static DWORD WINAPI mutexWorker(void* argument) {
    const wchar_t* key = static_cast<const wchar_t*>(argument);
    SetLastError(sentinel); HANDLE mutex = CreateMutexW(nullptr, TRUE, key);
    DWORD error = GetLastError();
    SetLastError(sentinel); BOOL released = ReleaseMutex(mutex);
    std::printf("mutex-existing-owner|%d|%lu|%d|%lu\n", mutex != nullptr, error, released != 0, GetLastError());
    if (mutex) CloseHandle(mutex);
    return 0;
}
static void otherObjects() {
    std::wstring key = name(L"Semaphore");
    SetLastError(sentinel); HANDLE first = CreateSemaphoreW(nullptr, 1, 2, key.c_str()); DWORD created = GetLastError();
    SetLastError(sentinel); HANDLE second = CreateSemaphoreA(nullptr, 0, 99, narrow(key).c_str()); DWORD existed = GetLastError();
    SetLastError(sentinel); HANDLE opened = OpenSemaphoreW(SEMAPHORE_ALL_ACCESS, FALSE, key.c_str()); DWORD openError = GetLastError();
    DWORD initial = WaitForSingleObject(second, 0), consumed = WaitForSingleObject(opened, 0);
    LONG previous = -1; BOOL released = ReleaseSemaphore(opened, 2, &previous);
    std::printf("semaphore-shared|%d|%lu|%d|%lu|%d|%lu|%lu|%lu|%d|%ld\n", first != nullptr, created, second != nullptr,
        existed, opened != nullptr, openError, initial, consumed, released != 0, previous);
    SetLastError(sentinel); result("semaphore-overflow", ReleaseSemaphore(first, 1, nullptr));
    SetLastError(sentinel); handle("semaphore-existing-invalid", CreateSemaphoreW(nullptr, -1, 0, key.c_str()));
    SetLastError(sentinel); handle("semaphore-ex-flags", CreateSemaphoreExW(nullptr, 0, 2, nullptr, 1, SEMAPHORE_ALL_ACCESS));
    CloseHandle(second); CloseHandle(first); CloseHandle(opened);
    key = name(L"Mutex");
    SetLastError(sentinel); HANDLE mutex = CreateMutexW(nullptr, TRUE, key.c_str()); created = GetLastError();
    HANDLE worker = CreateThread(nullptr, 0, mutexWorker, const_cast<wchar_t*>(key.c_str()), 0, nullptr);
    if (!worker || WaitForSingleObject(worker, 10000) != WAIT_OBJECT_0) { std::printf("sync-error|mutex-worker\n"); return; }
    CloseHandle(worker);
    SetLastError(sentinel); HANDLE alias = OpenMutexW(MUTEX_ALL_ACCESS, FALSE, key.c_str()); openError = GetLastError();
    DWORD acquired = WaitForSingleObject(alias, 0);
    BOOL releasedOnce = ReleaseMutex(alias), releasedTwice = ReleaseMutex(mutex);
    SetLastError(sentinel); BOOL releasedThird = ReleaseMutex(mutex); DWORD thirdError = GetLastError();
    std::printf("mutex-shared|%d|%lu|%d|%lu|%lu|%d|%d|%d|%lu\n", mutex != nullptr, created, alias != nullptr,
        openError, acquired, releasedOnce != 0, releasedTwice != 0, releasedThird != 0, thirdError);
    SetLastError(sentinel); handle("mutex-ex-flags", CreateMutexExW(nullptr, nullptr, 2, MUTEX_ALL_ACCESS));
    CloseHandle(alias); CloseHandle(mutex);
}
int main() {
    eventLifecycle();
    accessRights();
    otherObjects();
    extendedRights();
    return 0;
}
