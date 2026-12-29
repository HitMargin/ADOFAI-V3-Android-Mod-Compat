#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#pragma comment(lib, "user32.lib")
#include <cstdio>
#include <cstdint>
#include <cwchar>
#include <initializer_list>
#include <string>
#include <thread>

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
    for (DWORD flags : std::initializer_list<DWORD>{0u, 1u, 2u, 3u, 4u, 0xffffffffu}) {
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

static HANDLE synchronizationObject(unsigned kind, DWORD access, SECURITY_ATTRIBUTES* attributes = nullptr) {
    if (kind == 1) return CreateEventExW(attributes, nullptr, CREATE_EVENT_MANUAL_RESET | CREATE_EVENT_INITIAL_SET, access);
    if (kind == 2) return CreateSemaphoreExW(attributes, 1, 2, nullptr, 0, access);
    return CreateMutexExW(attributes, nullptr, 0, access);
}
static void handleFlags() {
    for (unsigned kind = 1; kind <= 3; ++kind) {
        for (DWORD length : std::initializer_list<DWORD>{0u, static_cast<DWORD>(sizeof(SECURITY_ATTRIBUTES) - 1), static_cast<DWORD>(sizeof(SECURITY_ATTRIBUTES))}) {
            for (BOOL inherit : {FALSE, TRUE}) {
                SECURITY_ATTRIBUTES attributes = {length, nullptr, inherit};
                SetLastError(sentinel);
                HANDLE value = synchronizationObject(kind, kind == 3 ? MUTEX_ALL_ACCESS : EVENT_ALL_ACCESS, &attributes);
                DWORD createError = GetLastError(), flags = 0xa5a5a5a5;
                SetLastError(sentinel); BOOL queried = GetHandleInformation(value, &flags); DWORD queryError = GetLastError();
                std::printf("handle-attributes-%u-%lu-%d|%d|%lu|%d|%lu|%lu\n", kind, length, inherit != 0,
                    value != nullptr, createError, queried != 0, flags, queryError);
                if (value) CloseHandle(value);
            }
        }
    }
    std::wstring key = name(L"Inherited");
    HANDLE original = CreateEventW(nullptr, TRUE, FALSE, key.c_str());
    for (BOOL inherit : {FALSE, TRUE}) {
        HANDLE alias = OpenEventW(SYNCHRONIZE, inherit, key.c_str());
        DWORD flags = 0;
        SetLastError(sentinel); BOOL queried = GetHandleInformation(alias, &flags);
        std::printf("handle-open-inherit-%d|%d|%lu|%lu\n", inherit != 0, queried != 0, flags, GetLastError());
        CloseHandle(alias);
    }
    CloseHandle(original);
    for (DWORD mask : std::initializer_list<DWORD>{0u, 1u, 2u, 3u, 4u, 0xffffffffu}) {
        for (DWORD flags : std::initializer_list<DWORD>{0u, 1u, 2u, 3u, 4u, 0xffffffffu}) {
            HANDLE value = CreateEventW(nullptr, TRUE, TRUE, nullptr);
            SetLastError(sentinel); BOOL changed = SetHandleInformation(value, mask, flags); DWORD changeError = GetLastError();
            DWORD actual = 0xa5a5a5a5;
            SetLastError(sentinel); BOOL queried = GetHandleInformation(value, &actual); DWORD queryError = GetLastError();
            std::printf("handle-flags-%lu-%lu|%d|%lu|%d|%lu|%lu\n", mask, flags, changed != 0, changeError,
                queried != 0, actual, queryError);
            SetHandleInformation(value, HANDLE_FLAG_PROTECT_FROM_CLOSE, 0);
            CloseHandle(value);
        }
    }
    HANDLE value = CreateEventW(nullptr, TRUE, TRUE, nullptr);
    SetHandleInformation(value, HANDLE_FLAG_PROTECT_FROM_CLOSE, HANDLE_FLAG_PROTECT_FROM_CLOSE);
    SetLastError(sentinel); BOOL closed = CloseHandle(value); DWORD closeError = GetLastError();
    DWORD flags = 0;
    BOOL alive = GetHandleInformation(value, &flags);
    std::printf("handle-protected-close|%d|%lu|%d|%lu\n", closed != 0, closeError, alive != 0, flags);
    SetHandleInformation(value, HANDLE_FLAG_PROTECT_FROM_CLOSE, 0); CloseHandle(value);
    for (unsigned index = 0; index < 3; ++index) {
        HANDLE invalid = index == 0 ? nullptr : reinterpret_cast<HANDLE>(static_cast<intptr_t>(index == 1 ? -1 : -2));
        DWORD actual = 0xa5a5a5a5;
        SetLastError(sentinel); BOOL queried = GetHandleInformation(invalid, &actual); DWORD queryError = GetLastError();
        SetLastError(sentinel); BOOL changed = SetHandleInformation(invalid, 3, 3); DWORD changeError = GetLastError();
        std::printf("handle-invalid-%u|%d|%lu|%lu|%d|%lu\n", index, queried != 0, actual, queryError, changed != 0, changeError);
    }
}
static void duplicateRights() {
    for (unsigned kind = 1; kind <= 3; ++kind) {
        DWORD allAccess = kind == 3 ? MUTEX_ALL_ACCESS : EVENT_ALL_ACCESS;
        for (DWORD sourceAccess : std::initializer_list<DWORD>{0u, 2u, SYNCHRONIZE, allAccess}) {
            for (DWORD access : std::initializer_list<DWORD>{0u, 2u, SYNCHRONIZE, allAccess, 0x8000u, MAXIMUM_ALLOWED, GENERIC_READ, GENERIC_WRITE, GENERIC_EXECUTE, GENERIC_ALL}) {
                for (DWORD options : std::initializer_list<DWORD>{0u, DUPLICATE_SAME_ACCESS}) {
                    HANDLE source = synchronizationObject(kind, sourceAccess);
                    SetHandleInformation(source, 3, 3);
                    HANDLE alias = reinterpret_cast<HANDLE>(static_cast<intptr_t>(0x12345678));
                    SetLastError(sentinel);
                    BOOL duplicated = DuplicateHandle(GetCurrentProcess(), source, GetCurrentProcess(), &alias, access, TRUE, options);
                    DWORD duplicateError = GetLastError();
                    DWORD flags = 0xa5a5a5a5;
                    SetLastError(sentinel); BOOL queried = GetHandleInformation(alias, &flags); DWORD queryError = GetLastError();
                    SetLastError(sentinel); DWORD waited = WaitForSingleObject(alias, 0); DWORD waitError = GetLastError();
                    SetLastError(sentinel);
                    BOOL modified = kind == 1 ? SetEvent(alias) : kind == 2 ? ReleaseSemaphore(alias, 1, nullptr) : ReleaseMutex(alias);
                    DWORD modifyError = GetLastError();
                    std::printf("handle-duplicate-rights-%u-%lu-%lu-%lu|%d|%lu|%d|%d|%lu|%lu|%lu|%lu|%d|%lu\n",
                        kind, sourceAccess, access, options, duplicated != 0, duplicateError, alias != nullptr,
                        queried != 0, flags, queryError, waited, waitError, modified != 0, modifyError);
                    if (duplicated && alias) CloseHandle(alias);
                    SetHandleInformation(source, HANDLE_FLAG_PROTECT_FROM_CLOSE, 0); CloseHandle(source);
                }
            }
        }
    }
    for (DWORD options : std::initializer_list<DWORD>{0u, 1u, 2u, 3u, 4u, 5u, 7u, 0xffffffffu}) {
        for (BOOL protect : {FALSE, TRUE}) {
            HANDLE source = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            SetHandleInformation(source, 3, protect ? 3 : 1);
            HANDLE alias = reinterpret_cast<HANDLE>(static_cast<intptr_t>(0x12345678));
            SetLastError(sentinel);
            BOOL duplicated = DuplicateHandle(GetCurrentProcess(), source, GetCurrentProcess(), &alias, EVENT_ALL_ACCESS, FALSE, options);
            DWORD duplicateError = GetLastError(), flags = 0;
            SetLastError(sentinel); BOOL alive = GetHandleInformation(source, &flags); DWORD sourceError = GetLastError();
            // CLOSE_SOURCE may immediately reuse the numeric value for the new
            // handle. Compare the original handle independently of this reuse.
            BOOL originalAlive = alive && alias != source;
            DWORD originalFlags = originalAlive ? flags : 0;
            DWORD originalError = alias == source ? ERROR_INVALID_HANDLE : sourceError;
            std::printf("handle-duplicate-options-%lu-%d|%d|%lu|%d|%d|%lu|%lu\n", options, protect != 0,
                duplicated != 0, duplicateError, alias != nullptr, originalAlive != 0, originalFlags, originalError);
            if (duplicated && alias) CloseHandle(alias);
            if (alive) { SetHandleInformation(source, HANDLE_FLAG_PROTECT_FROM_CLOSE, 0); CloseHandle(source); }
        }
    }
    for (unsigned index = 0; index < 5; ++index) {
        HANDLE source = CreateEventW(nullptr, TRUE, FALSE, nullptr), alias = nullptr;
        SetHandleInformation(source, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
        HANDLE process = index == 0 || index == 2 ? nullptr : reinterpret_cast<HANDLE>(static_cast<intptr_t>(-2));
        SetLastError(sentinel);
        BOOL duplicated = index < 2 ? DuplicateHandle(process, source, GetCurrentProcess(), &alias, 0, FALSE, DUPLICATE_CLOSE_SOURCE | DUPLICATE_SAME_ACCESS) :
            index < 4 ? DuplicateHandle(GetCurrentProcess(), source, process, &alias, 0, FALSE, DUPLICATE_CLOSE_SOURCE | DUPLICATE_SAME_ACCESS) :
            DuplicateHandle(GetCurrentProcess(), source, GetCurrentProcess(), nullptr, 0, FALSE, DUPLICATE_CLOSE_SOURCE | DUPLICATE_SAME_ACCESS);
        DWORD duplicateError = GetLastError(), flags = 0;
        SetLastError(sentinel); BOOL alive = GetHandleInformation(source, &flags); DWORD sourceError = GetLastError();
        // The old inheritable handle can also be reused when no output is
        // requested. Its replacement is explicitly non-inheritable.
        BOOL originalAlive = alive && (flags & HANDLE_FLAG_INHERIT) != 0;
        std::printf("handle-duplicate-invalid-%u|%d|%lu|%d|%d|%lu\n", index, duplicated != 0, duplicateError,
            alias != nullptr, originalAlive != 0, originalAlive ? sourceError : ERROR_INVALID_HANDLE);
        if (duplicated && alias) CloseHandle(alias);
        if (alive) CloseHandle(source);
    }
}
static void fileHandles() {
    wchar_t folder[MAX_PATH + 1] = {};
    if (!GetTempPathW(MAX_PATH + 1, folder)) { std::printf("sync-error|temp-path\n"); return; }
    std::wstring path = folder + name(L"Handles.bin");
    SECURITY_ATTRIBUTES attributes = {sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE source = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        &attributes, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD flags = 0;
    SetLastError(sentinel); BOOL queried = GetHandleInformation(source, &flags); DWORD queryError = GetLastError();
    std::printf("handle-file-inherit|%d|%d|%lu|%lu\n", source != INVALID_HANDLE_VALUE, queried != 0, flags, queryError);
    const char text[] = "ABCD"; DWORD written = 0;
    BOOL wrote = WriteFile(source, text, 4, &written, nullptr);
    LARGE_INTEGER zero = {}; SetFilePointerEx(source, zero, nullptr, FILE_BEGIN);
    SetHandleInformation(source, 3, 3);
    HANDLE alias = nullptr;
    SetLastError(sentinel);
    BOOL duplicated = DuplicateHandle(GetCurrentProcess(), source, GetCurrentProcess(), &alias, 0, FALSE, DUPLICATE_SAME_ACCESS);
    DWORD duplicateError = GetLastError(); flags = 0xa5a5a5a5;
    GetHandleInformation(alias, &flags);
    char first = 0, second = 0, third = 0; DWORD count = 0;
    BOOL readFirst = ReadFile(source, &first, 1, &count, nullptr), readSecond = ReadFile(alias, &second, 1, &count, nullptr);
    SetLastError(sentinel); BOOL protectedClose = CloseHandle(source); DWORD closeError = GetLastError();
    SetHandleInformation(source, HANDLE_FLAG_PROTECT_FROM_CLOSE, 0); CloseHandle(source);
    BOOL readThird = ReadFile(alias, &third, 1, &count, nullptr);
    std::printf("handle-file-duplicate|%d|%lu|%d|%lu|%d|%lu|%d|%d|%d|%d|%d|%d|%d|%lu\n", duplicated != 0, duplicateError,
        wrote != 0, written, alias != nullptr, flags, readFirst != 0, static_cast<int>(first), readSecond != 0,
        static_cast<int>(second), readThird != 0, static_cast<int>(third), protectedClose != 0, closeError);
    CloseHandle(alias); DeleteFileW(path.c_str());
    for (DWORD access : std::initializer_list<DWORD>{0u, GENERIC_READ, GENERIC_WRITE, GENERIC_READ | GENERIC_WRITE, 0x8000u, MAXIMUM_ALLOWED}) {
        HANDLE input = CreateFileW(L"NUL", GENERIC_READ, 7, nullptr, OPEN_EXISTING, 0, nullptr);
        HANDLE output = reinterpret_cast<HANDLE>(static_cast<intptr_t>(0x12345678));
        SetLastError(sentinel);
        BOOL copied = DuplicateHandle(GetCurrentProcess(), input, GetCurrentProcess(), &output, access, FALSE, 0);
        DWORD copyError = GetLastError();
        char byte = 0; count = 0;
        SetLastError(sentinel); BOOL read = ReadFile(output, &byte, 1, &count, nullptr); DWORD readError = GetLastError();
        SetLastError(sentinel); BOOL write = WriteFile(output, &byte, 1, &count, nullptr); DWORD writeError = GetLastError();
        std::printf("handle-file-rights-%lu|%d|%lu|%d|%d|%lu|%d|%lu\n", access, copied != 0, copyError,
            output != nullptr, read != 0, readError, write != 0, writeError);
        if (copied && output) CloseHandle(output);
        CloseHandle(input);
    }
    for (DWORD sourceAccess : std::initializer_list<DWORD>{0u, GENERIC_WRITE, GENERIC_READ | GENERIC_WRITE})
    for (DWORD access : std::initializer_list<DWORD>{0u, GENERIC_READ, GENERIC_WRITE, GENERIC_READ | GENERIC_WRITE,
        FILE_READ_DATA, FILE_WRITE_DATA, GENERIC_ALL, MAXIMUM_ALLOWED, GENERIC_EXECUTE}) {
        HANDLE input = CreateFileW(L"NUL", sourceAccess, 7, nullptr, OPEN_EXISTING, 0, nullptr);
        HANDLE output = reinterpret_cast<HANDLE>(static_cast<intptr_t>(0x12345678));
        SetLastError(sentinel);
        BOOL copied = DuplicateHandle(GetCurrentProcess(), input, GetCurrentProcess(), &output, access, FALSE, 0);
        DWORD copyError = GetLastError(); count = 0;
        char byte = 0;
        SetLastError(sentinel); BOOL read = ReadFile(output, &byte, 1, &count, nullptr); DWORD readError = GetLastError();
        SetLastError(sentinel); BOOL write = WriteFile(output, &byte, 1, &count, nullptr); DWORD writeError = GetLastError();
        std::printf("handle-file-source-%lu-%lu|%d|%lu|%d|%d|%lu|%d|%lu\n", sourceAccess, access, copied != 0, copyError,
            output != nullptr, read != 0, readError, write != 0, writeError);
        if (copied && output) CloseHandle(output);
        CloseHandle(input);
    }
}


static void timerLifecycle(bool manual) {
    const char *kind = manual ? "manual" : "auto";
    std::wstring key = name(manual ? L"TimerManual" : L"TimerAuto");
    SetLastError(sentinel);
    HANDLE first = CreateWaitableTimerW(nullptr, manual, key.c_str());
    DWORD created = GetLastError();
    SetLastError(sentinel);
    HANDLE second = CreateWaitableTimerA(nullptr, !manual, narrow(key).c_str());
    DWORD existed = GetLastError();
    SetLastError(sentinel);
    HANDLE opened = OpenWaitableTimerW(TIMER_ALL_ACCESS, FALSE, key.c_str());
    DWORD openError = GetLastError();
    std::printf("timer-%s-create|%d|%lu|%d|%lu|%d|%lu|%lu\n", kind,
        first != nullptr, created, second != nullptr, existed, opened != nullptr, openError, WaitForSingleObject(first, 0));
    LARGE_INTEGER due{}; due.QuadPart = -100000;
    SetLastError(sentinel);
    BOOL set = SetWaitableTimer(first, &due, 0, nullptr, nullptr, FALSE);
    DWORD setError = GetLastError();
    DWORD waited = WaitForSingleObject(opened, 1000);
    DWORD repeated = WaitForSingleObject(second, 0);
    SetLastError(sentinel);
    BOOL cancelled = CancelWaitableTimer(first);
    DWORD cancelError = GetLastError();
    std::printf("timer-%s-signal|%d|%lu|%lu|%lu|%d|%lu|%lu\n", kind,
        set != FALSE, setError, waited, repeated, cancelled != FALSE, cancelError, WaitForSingleObject(first, 0));
    due.QuadPart = -600000000;
    SetLastError(sentinel); set = SetWaitableTimer(first, &due, 0, nullptr, nullptr, FALSE); setError = GetLastError();
    waited = WaitForSingleObject(first, 0);
    SetLastError(sentinel); cancelled = CancelWaitableTimer(first); cancelError = GetLastError();
    std::printf("timer-%s-rearm|%d|%lu|%lu|%d|%lu|%lu\n", kind,
        set != FALSE, setError, waited, cancelled != FALSE, cancelError, WaitForSingleObject(first, 0));
    due.QuadPart = 1;
    SetLastError(sentinel); set = SetWaitableTimer(first, &due, 0, nullptr, nullptr, FALSE); setError = GetLastError();
    waited = WaitForSingleObject(first, 1000);
    std::printf("timer-%s-absolute|%d|%lu|%lu\n", kind, set != FALSE, setError, waited);
    SetLastError(sentinel); result(manual ? "timer-manual-setevent" : "timer-auto-setevent", SetEvent(first));
    SetLastError(sentinel); result(manual ? "timer-manual-resetevent" : "timer-auto-resetevent", ResetEvent(first));
    SetLastError(sentinel); handle(manual ? "timer-manual-conflict" : "timer-auto-conflict", CreateEventW(nullptr, TRUE, FALSE, key.c_str()));
    CloseHandle(first); CloseHandle(second);
    SetLastError(sentinel); HANDLE alias = OpenWaitableTimerA(TIMER_ALL_ACCESS, TRUE, narrow(key).c_str());
    DWORD aliasError = GetLastError();
    DWORD flags = 0; BOOL queried = GetHandleInformation(alias, &flags);
    std::printf("timer-%s-survive|%d|%lu|%d|%lu\n", kind, alias != nullptr, aliasError, queried != FALSE, flags);
    CloseHandle(opened); CloseHandle(alias);
    SetLastError(sentinel); handle(manual ? "timer-manual-gone" : "timer-auto-gone", OpenWaitableTimerW(TIMER_ALL_ACCESS, FALSE, key.c_str()));
}
static void timerRights() {
    std::wstring key = name(L"TimerRights");
    HANDLE timer = CreateWaitableTimerW(nullptr, FALSE, key.c_str());
    LARGE_INTEGER due{}; due.QuadPart = -600000000;
    for (DWORD access : std::initializer_list<DWORD>{0u, 1u, 2u, SYNCHRONIZE, TIMER_ALL_ACCESS,
        GENERIC_READ, GENERIC_WRITE, GENERIC_EXECUTE, GENERIC_ALL, MAXIMUM_ALLOWED, 0x8000u, 0xffffffffu}) {
        SetLastError(sentinel); HANDLE opened = OpenWaitableTimerW(access, FALSE, key.c_str());
        DWORD openError = GetLastError();
        SetLastError(sentinel); BOOL set = SetWaitableTimer(opened, &due, 0, nullptr, nullptr, FALSE); DWORD setError = GetLastError();
        SetLastError(sentinel); BOOL cancelled = CancelWaitableTimer(opened); DWORD cancelError = GetLastError();
        SetLastError(sentinel); DWORD waited = WaitForSingleObject(opened, 0); DWORD waitError = GetLastError();
        std::printf("timer-rights-%lu|%d|%lu|%d|%lu|%d|%lu|%lu|%lu\n", access,
            opened != nullptr, openError, set != FALSE, setError, cancelled != FALSE, cancelError, waited, waitError);
        if (opened) CloseHandle(opened);
    }
    CloseHandle(timer);
    for (DWORD flags : std::initializer_list<DWORD>{0u, 1u, 2u, 3u, 4u, 0xffffffffu}) {
        SetLastError(sentinel);
        HANDLE value = CreateWaitableTimerExW(nullptr, nullptr, flags, TIMER_ALL_ACCESS);
        DWORD error = GetLastError();
        std::printf("timer-ex-%lu|%d|%lu\n", flags, value != nullptr, error);
        if (value) CloseHandle(value);
    }
    for (DWORD access : std::initializer_list<DWORD>{0u, 1u, 2u, SYNCHRONIZE, TIMER_ALL_ACCESS, 0x8000u}) {
        SetLastError(sentinel); HANDLE value = CreateWaitableTimerExW(nullptr, nullptr, 0, access); DWORD createError = GetLastError();
        SetLastError(sentinel); BOOL set = SetWaitableTimer(value, &due, 0, nullptr, nullptr, FALSE); DWORD setError = GetLastError();
        SetLastError(sentinel); BOOL cancelled = CancelWaitableTimer(value); DWORD cancelError = GetLastError();
        SetLastError(sentinel); DWORD waited = WaitForSingleObject(value, 0); DWORD waitError = GetLastError();
        std::printf("timer-create-rights-%lu|%d|%lu|%d|%lu|%d|%lu|%lu|%lu\n", access,
            value != nullptr, createError, set != FALSE, setError, cancelled != FALSE, cancelError, waited, waitError);
        if (value) CloseHandle(value);
    }
}
static void timerPointerProbe(const char* label, HANDLE timer, LARGE_INTEGER* due) {
    SetLastError(sentinel);
    __try {
        BOOL value = SetWaitableTimer(timer, due, 0, nullptr, nullptr, FALSE);
        result(label, value);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        std::printf("%s|exception|%08lX\n", label, GetExceptionCode());
    }
}
static void timerValidation() {
    HANDLE timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    LARGE_INTEGER due{}; due.QuadPart = -100000;
    timerPointerProbe("timer-null-due", timer, nullptr);
    timerPointerProbe("timer-invalid-due", timer, reinterpret_cast<LARGE_INTEGER*>(1));
    SetLastError(sentinel); result("timer-invalid-handle", SetWaitableTimer(nullptr, &due, 0, nullptr, nullptr, FALSE));
    timerPointerProbe("timer-invalid-both", nullptr, nullptr);
    SetLastError(sentinel); result("timer-negative-period", SetWaitableTimer(timer, &due, -1, nullptr, nullptr, FALSE));
    SetLastError(sentinel); result("timer-wrong-kind", SetWaitableTimer(event, &due, 0, nullptr, nullptr, FALSE));
    SetLastError(sentinel); result("timer-cancel-wrong", CancelWaitableTimer(event));
    SetLastError(sentinel); result("timer-cancel-null", CancelWaitableTimer(nullptr));
    SetLastError(sentinel); result("timer-cancel-idle", CancelWaitableTimer(timer));
    SetLastError(sentinel); BOOL set = SetWaitableTimerEx(timer, &due, 0, nullptr, nullptr, nullptr, 50); DWORD error = GetLastError();
    DWORD waited = WaitForSingleObject(timer, 1000);
    std::printf("timer-set-ex|%d|%lu|%lu\n", set != FALSE, error, waited);
    due.QuadPart = -10000;
    SetLastError(sentinel); set = SetWaitableTimer(timer, &due, 20, nullptr, nullptr, FALSE); error = GetLastError();
    DWORD first = WaitForSingleObject(timer, 1000), second = WaitForSingleObject(timer, 1000);
    SetLastError(sentinel); BOOL cancelled = CancelWaitableTimer(timer); DWORD cancelError = GetLastError();
    WaitForSingleObject(timer, 0);
    DWORD after = WaitForSingleObject(timer, 80);
    std::printf("timer-periodic|%d|%lu|%lu|%lu|%d|%lu|%lu\n", set != FALSE, error, first, second, cancelled != FALSE, cancelError, after);

    due.QuadPart = -100000;
    SetLastError(sentinel); set = SetWaitableTimer(timer, &due, 0, nullptr, nullptr, TRUE); error = GetLastError();
    waited = WaitForSingleObject(timer, 1000);
    std::printf("timer-resume|%d|%lu|%lu\n", set != FALSE, error, waited);
    due.QuadPart = 0;
    SetLastError(sentinel); set = SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE); error = GetLastError();
    waited = WaitForSingleObject(timer, 1000);
    std::printf("timer-zero-due|%d|%lu|%lu\n", set != FALSE, error, waited);
    for (bool negative : {false, true}) {
        due.QuadPart = negative ? INT64_MIN : INT64_MAX;
        SetLastError(sentinel); set = SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE); error = GetLastError();
        waited = WaitForSingleObject(timer, 0);
        SetLastError(sentinel); cancelled = CancelWaitableTimer(timer); cancelError = GetLastError();
        std::printf("timer-long-%s|%d|%lu|%lu|%d|%lu\n", negative ? "relative" : "absolute", set != FALSE, error, waited, cancelled != FALSE, cancelError);
    }
    FILETIME now{}; GetSystemTimeAsFileTime(&now);
    due.LowPart = now.dwLowDateTime; due.HighPart = static_cast<LONG>(now.dwHighDateTime); due.QuadPart += 100000;
    SetLastError(sentinel); set = SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE); error = GetLastError();
    waited = WaitForSingleObject(timer, 1000);
    std::printf("timer-future-absolute|%d|%lu|%lu\n", set != FALSE, error, waited);

    CloseHandle(timer); CloseHandle(event);
}



struct TimerApcContext {
    DWORD owner = 0;
    LONG calls = 0;
    bool sameThread = true;
    bool timePresent = true;
    HANDLE timer = nullptr;
    bool completion = false;
    BOOL armed = FALSE;
};
static VOID CALLBACK timerCompletion(LPVOID argument, DWORD low, DWORD high) {
    auto* context = static_cast<TimerApcContext*>(argument);
    if (!context) return;
    ++context->calls;
    context->sameThread = context->sameThread && GetCurrentThreadId() == context->owner;
    context->timePresent = context->timePresent && (low != 0 || high != 0);
    SetLastError(0x2345);
}
static DWORD WINAPI timerOwnerThread(LPVOID argument) {
    auto* context = static_cast<TimerApcContext*>(argument);
    context->owner = GetCurrentThreadId();
    LARGE_INTEGER due{}; due.QuadPart = -1500000;
    context->armed = SetWaitableTimer(context->timer, &due, 0,
        context->completion ? timerCompletion : nullptr, context, FALSE);
    return 0;
}
static void timerApcLifecycle() {
    LARGE_INTEGER due{}; due.QuadPart = -10000;
    TimerApcContext first{}; first.owner = GetCurrentThreadId();
    HANDLE timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    SetLastError(sentinel);
    BOOL armed = SetWaitableTimer(timer, &due, 0, timerCompletion, &first, FALSE);
    DWORD error = GetLastError(), signaled = WaitForSingleObject(timer, 1000);
    LONG before = first.calls;
    DWORD normal = SleepEx(0, FALSE);
    SetLastError(sentinel); DWORD delivered = SleepEx(0, TRUE); DWORD deliveredError = GetLastError();
    DWORD drained = SleepEx(0, TRUE);
    std::printf("timer-apc-basic|%d|%lu|%lu|%ld|%lu|%lu|%lu|%lu|%ld|%d|%d\n",
        armed != FALSE, error, signaled, before, normal, delivered, deliveredError, drained,
        first.calls, first.sameThread, first.timePresent);
    CloseHandle(timer);
    for (int mode = 0; mode < 5; ++mode) {
        TimerApcContext context{}; context.owner = GetCurrentThreadId();
        timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        due.QuadPart = -10000;
        SetWaitableTimer(timer, &due, 0, timerCompletion, &context, FALSE);
        DWORD waited = WaitForSingleObject(timer, 1000);
        SetLastError(sentinel); BOOL changed = TRUE;
        if (mode == 1) changed = CancelWaitableTimer(timer);
        if (mode == 2) changed = CloseHandle(timer);
        if (mode == 3 || mode == 4) {
            due.QuadPart = -300000000;
            changed = SetWaitableTimer(timer, &due, 0, mode == 4 ? timerCompletion : nullptr, &context, FALSE);
        }
        error = GetLastError();
        SetLastError(sentinel); delivered = SleepEx(0, TRUE); deliveredError = GetLastError();
        std::printf("timer-apc-pending-%d|%lu|%d|%lu|%lu|%lu|%ld|%d|%d\n",
            mode, waited, changed != FALSE, error, delivered, deliveredError,
            context.calls, context.sameThread, context.timePresent);
        if (mode != 2) { CancelWaitableTimer(timer); CloseHandle(timer); }
    }
    for (int mode = 0; mode < 6; ++mode) {
        TimerApcContext context{}; context.owner = GetCurrentThreadId();
        timer = CreateWaitableTimerW(nullptr, TRUE, nullptr);
        HANDLE event = CreateEventW(nullptr, TRUE, mode != 2, nullptr);
        due.QuadPart = -10000;
        SetWaitableTimer(timer, &due, 0, timerCompletion, &context, FALSE);
        DWORD waited = WaitForSingleObject(timer, 1000);
        HANDLE values[2] = {timer, event};
        SetLastError(sentinel); delivered = WAIT_FAILED;
        if (mode == 0) delivered = WaitForSingleObjectEx(timer, 0, TRUE);
        if (mode == 1 || mode == 2) delivered = WaitForMultipleObjectsEx(2, values, mode == 2, 0, TRUE);
        if (mode == 3) delivered = WaitForSingleObjectEx(reinterpret_cast<HANDLE>(1), 0, TRUE);
        if (mode == 4) delivered = MsgWaitForMultipleObjectsEx(0, nullptr, 0, 0, MWMO_ALERTABLE);
        if (mode == 5) delivered = MsgWaitForMultipleObjectsEx(1, values, 0, 0, MWMO_ALERTABLE);
        deliveredError = GetLastError(); before = context.calls;
        drained = SleepEx(0, TRUE);
        std::printf("timer-apc-wait-%d|%lu|%lu|%lu|%ld|%lu|%ld|%d|%d\n",
            mode, waited, delivered, deliveredError, before, drained,
            context.calls, context.sameThread, context.timePresent);
        CloseHandle(event); CloseHandle(timer);
    }
    for (int mode = 0; mode < 6; ++mode) {
        MSG message{}; while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {}
        TimerApcContext context{}; context.owner = GetCurrentThreadId();
        timer = CreateWaitableTimerW(nullptr, TRUE, nullptr);
        due.QuadPart = -10000;
        SetWaitableTimer(timer, &due, 0, timerCompletion, &context, FALSE);
        DWORD waited = WaitForSingleObject(timer, 1000);
        PostThreadMessageW(GetCurrentThreadId(), WM_APP + 0x42, mode, 0);
        if (mode == 2 || mode == 3) PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);
        DWORD flags = MWMO_ALERTABLE | ((mode == 1 || mode == 3) ? MWMO_INPUTAVAILABLE : 0) |
            (mode == 4 ? MWMO_WAITALL : 0);
        HANDLE object = mode == 5 ? CreateEventW(nullptr, TRUE, FALSE, nullptr) : timer;
        SetLastError(sentinel);
        delivered = MsgWaitForMultipleObjectsEx(mode >= 4 ? 1 : 0, &object, 0, QS_POSTMESSAGE, flags);
        deliveredError = GetLastError(); before = context.calls;
        drained = SleepEx(0, TRUE);
        std::printf("timer-apc-queue-%d|%lu|%lu|%lu|%ld|%lu|%ld|%d|%d\n",
            mode, waited, delivered, deliveredError, before, drained,
            context.calls, context.sameThread, context.timePresent);
        if (mode == 5) CloseHandle(object);
        CloseHandle(timer);
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {}
    }
    for (int mode = 0; mode < 8; ++mode) {
        TimerApcContext context{}; context.owner = GetCurrentThreadId();
        HANDLE objects[64]{};
        for (int index = 0; index != 64; ++index)
            objects[index] = CreateEventW(nullptr, TRUE, !(mode & 2) || index != 63, nullptr);
        timer = nullptr;
        if (mode & 4) {
            timer = CreateWaitableTimerW(nullptr, TRUE, nullptr); due.QuadPart = -10000;
            SetWaitableTimer(timer, &due, 0, timerCompletion, &context, FALSE);
            WaitForSingleObject(timer, 1000);
        }
        SetLastError(sentinel);
        delivered = WaitForMultipleObjectsEx(64, objects, mode & 1, 0, TRUE);
        deliveredError = GetLastError(); before = context.calls;
        drained = SleepEx(0, TRUE);
        std::printf("timer-apc-64-%d|%lu|%lu|%ld|%lu|%ld|%d|%d\n", mode,
            delivered, deliveredError, before, drained, context.calls, context.sameThread, context.timePresent);
        if (timer) CloseHandle(timer);
        for (HANDLE object : objects) CloseHandle(object);
    }
    TimerApcContext periodic{}; periodic.owner = GetCurrentThreadId();
    timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    due.QuadPart = -10000;
    SetLastError(sentinel); armed = SetWaitableTimer(timer, &due, 100, timerCompletion, &periodic, FALSE); error = GetLastError();
    signaled = WaitForSingleObject(timer, 1000); Sleep(350);
    before = periodic.calls;
    SetLastError(sentinel); delivered = SleepEx(0, TRUE); deliveredError = GetLastError();
    CancelWaitableTimer(timer);
    std::printf("timer-apc-periodic|%d|%lu|%lu|%ld|%lu|%lu|%ld|%d|%d\n",
        armed != FALSE, error, signaled, before, delivered, deliveredError,
        periodic.calls, periodic.sameThread, periodic.timePresent);
    CloseHandle(timer);
    for (bool completion : {false, true}) {
        TimerApcContext context{}; context.completion = completion;
        context.timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        HANDLE thread = CreateThread(nullptr, 0, timerOwnerThread, &context, 0, nullptr);
        if (!thread || WaitForSingleObject(thread, 1000) != WAIT_OBJECT_0) {
            std::printf("sync-error|timer-apc-thread\n"); return;
        }
        CloseHandle(thread);
        DWORD waited = WaitForSingleObject(context.timer, 350);
        delivered = SleepEx(0, TRUE);
        std::printf("timer-apc-exit-%d|%d|%lu|%lu|%ld\n",
            completion, context.armed != FALSE, waited, delivered, context.calls);
        CloseHandle(context.timer);
    }
}

struct ApcGuiObservation {
    HANDLE entered = nullptr;
    HWND window = nullptr;
    DWORD earlyError = 0, lateError = 0;
    BOOL earlyHung = FALSE, lateHung = FALSE;
    unsigned calls = 0;
};
static void CALLBACK guiCompletion(void *argument, DWORD, DWORD) {
    auto context = static_cast<ApcGuiObservation *>(argument);
    ++context->calls;
    SetEvent(context->entered);
    Sleep(6500);
    SetLastError(0x2345);
}
static LRESULT CALLBACK apcWindowProcedure(HWND window, UINT message, WPARAM w, LPARAM l) {
    return DefWindowProcW(window, message, w, l);
}
static void timerApcGuiState() {
    const wchar_t *name = L"AdoFai.Win32.Sync.ApcGui";
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW type{};
    type.cbSize = sizeof(type); type.lpfnWndProc = apcWindowProcedure;
    type.hInstance = instance; type.lpszClassName = name;
    ATOM registered = RegisterClassExW(&type);
    std::printf("timer-apc-gui-register|%d\n", registered != 0);
    for (unsigned mode = 0; mode != 4; ++mode) {
        ApcGuiObservation context;
        context.entered = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        context.window = CreateWindowExW(0, name, L"APC", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, instance, nullptr);
        MSG message{};
        PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);
        HANDLE timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        LARGE_INTEGER due{}; due.QuadPart = mode == 3 ? -60000000 : -10000;
        SetWaitableTimer(timer, &due, 0, guiCompletion, &context, FALSE);
        std::thread observer([&] {
            if (WaitForSingleObject(context.entered, 15000) != WAIT_OBJECT_0) return;
            Sleep(500);
            SetLastError(0x55aa); context.earlyHung = IsHungAppWindow(context.window);
            context.earlyError = GetLastError();
            Sleep(5000);
            SetLastError(0x55aa); context.lateHung = IsHungAppWindow(context.window);
            context.lateError = GetLastError();
        });
        ULONGLONG started = GetTickCount64();
        DWORD waited;
        do {
            DWORD remaining = static_cast<DWORD>(10000 - (GetTickCount64() - started));
            SetLastError(sentinel);
            waited = mode == 0 ? SleepEx(remaining, TRUE) :
                MsgWaitForMultipleObjectsEx(0, nullptr, remaining, QS_ALLINPUT, MWMO_ALERTABLE | (mode == 2 ? MWMO_INPUTAVAILABLE : 0));
            if (mode == 0 || waited != WAIT_OBJECT_0) break;
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) { }
        } while (GetTickCount64() - started < 10000);
        DWORD error = GetLastError();
        observer.join();
        SetLastError(0x55aa); BOOL after = IsHungAppWindow(context.window); DWORD afterError = GetLastError();
        std::printf("timer-apc-gui-%u|%d|%lu|%lu|%u|%d|%lu|%d|%lu|%d|%lu\n", mode,
            context.window != nullptr, waited, error, context.calls, context.earlyHung != FALSE, context.earlyError,
            context.lateHung != FALSE, context.lateError, after != FALSE, afterError);
        CancelWaitableTimer(timer); CloseHandle(timer); CloseHandle(context.entered);
        DestroyWindow(context.window);
    }
    std::printf("timer-apc-gui-unregister|%d\n", UnregisterClassW(name, instance) != FALSE);
}
static void timerApcFutureWaits() {
    for (unsigned mode = 0; mode != 6; ++mode) {
        TimerApcContext context{}; context.owner = GetCurrentThreadId();
        HANDLE timer = CreateWaitableTimerW(nullptr, mode >= 3, nullptr);
        HANDLE event = CreateEventW(nullptr, TRUE, mode % 3 == 2, nullptr);
        HANDLE objects[] = {timer, event};
        LARGE_INTEGER due{}; due.QuadPart = -200000;
        SetLastError(sentinel);
        BOOL armed = SetWaitableTimer(timer, &due, 0, timerCompletion, &context, FALSE);
        DWORD armError = GetLastError();
        SetLastError(sentinel);
        DWORD waited = mode % 3 == 0 ? WaitForSingleObjectEx(timer, 2000, TRUE) :
            WaitForMultipleObjectsEx(2, objects, mode % 3 == 2, 2000, TRUE);
        DWORD waitError = GetLastError(); LONG before = context.calls;
        DWORD signaled = WaitForSingleObject(timer, 0), drained = SleepEx(0, TRUE);
        std::printf("timer-apc-future-%u|%d|%lu|%lu|%lu|%ld|%lu|%lu|%ld|%d|%d\n", mode,
            armed != FALSE, armError, waited, waitError, before, signaled, drained,
            context.calls, context.sameThread, context.timePresent);
        CloseHandle(event); CloseHandle(timer);
    }
}
int main() {
    eventLifecycle();
    accessRights();
    otherObjects();
    extendedRights();
    handleFlags();
    duplicateRights();
    fileHandles();
    timerLifecycle(false);
    timerLifecycle(true);
    timerRights();
    timerValidation();
    timerApcLifecycle();
    timerApcGuiState();
    timerApcFutureWaits();
    return 0;
}
