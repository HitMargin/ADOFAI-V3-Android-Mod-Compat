#include <windows.h>

#ifdef ADOFAI_LOADER_FIXTURE
__declspec(dllexport) int loader_fixture(void) { return 42; }
#else
#include <stdio.h>
#include <string.h>

#define SENTINEL 0x55aau
#define FIXTURE_A "Win32ModuleLoaderFixture.dll"
#define FIXTURE_W L"Win32ModuleLoaderFixture.dll"
static int process_data;

static void query(const char *label, int wide, DWORD flags, const void *name, HMODULE expected)
{
    HMODULE output = (HMODULE)(ULONG_PTR)0x12345678;
    SetLastError(SENTINEL);
    BOOL ok = wide ? GetModuleHandleExW(flags, (LPCWSTR)name, &output) :
        GetModuleHandleExA(flags, (LPCSTR)name, &output);
    DWORD error = GetLastError();
    printf("handle|%s|%s|%lu|%d|%lu|%d|%d\n", wide ? "W" : "A", label, flags,
        ok != 0, error, output == expected, output == NULL);
    if (ok && !(flags & GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT)) FreeLibrary(output);
}

static void file_name(int wide, const char *label, HMODULE module, DWORD size)
{
    char ansi[MAX_PATH];
    WCHAR unicode[MAX_PATH];
    memset(ansi, 0x7e, sizeof(ansi));
    memset(unicode, 0x7e, sizeof(unicode));
    SetLastError(SENTINEL);
    DWORD length = wide ? GetModuleFileNameW(module, unicode, size) : GetModuleFileNameA(module, ansi, size);
    DWORD error = GetLastError();
    DWORD last = size == 0 ? 0 : size - 1;
    printf("filename|%s|%s|%lu|%lu|%lu|%u|%u\n", wide ? "W" : "A", label, size, length, error,
        wide ? (unsigned)unicode[last] : (unsigned)(unsigned char)ansi[last],
        wide ? (unsigned)unicode[size] : (unsigned)(unsigned char)ansi[size]);
}

int main(void)
{
    HMODULE process = GetModuleHandleW(NULL);
    HMODULE original = LoadLibraryW(L".\\" FIXTURE_W);
    if (!original) return 1;
    FARPROC symbol = GetProcAddress(original, "loader_fixture");
    if (!symbol) return 2;
    char long_a[MAX_PATH];
    WCHAR long_w[MAX_PATH];
    DWORD full_a = GetModuleFileNameA(original, long_a, MAX_PATH);
    DWORD full_w = GetModuleFileNameW(original, long_w, MAX_PATH);
    if (full_a < 5 || full_w < 5 || full_a >= MAX_PATH - 1 || full_w >= MAX_PATH - 1) return 3;
    for (int wide = 0; wide < 2; ++wide) {
        const void *name = wide ? (const void *)FIXTURE_W : FIXTURE_A;
        const void *full_name = wide ? (const void *)long_w : long_a;
        const void *missing = wide ? (const void *)L"NoSuchAdoFaiModule.dll" : "NoSuchAdoFaiModule.dll";
        const void *address = (const void *)(ULONG_PTR)symbol;
        query("name", wide, 0, name, original);
        query("full-path", wide, 2, full_name, original);
        query("missing", wide, 0, missing, NULL);
        query("process", wide, 0, NULL, process);
        query("process-borrowed", wide, 2, NULL, process);
        query("address", wide, 4, address, original);
        query("address-borrowed", wide, 6, address, original);
        query("process-address", wide, 4, &process_data, process);
        query("null-address", wide, 4, NULL, NULL);
        query("missing-address", wide, 4, (const void *)(ULONG_PTR)1, NULL);
        query("invalid-fields", wide, 3, name, NULL);
        query("invalid-address-fields", wide, 7, address, NULL);
        query("unknown-flags", wide, 8, name, NULL);
        SetLastError(SENTINEL);
        BOOL ok = wide ? GetModuleHandleExW(2, (LPCWSTR)name, NULL) :
            GetModuleHandleExA(2, (LPCSTR)name, NULL);
        printf("null-output|%s|%d|%lu\n", wide ? "W" : "A", ok != 0, GetLastError());
        file_name(wide, "empty", original, 0);
        file_name(wide, "unit", original, 1);
        file_name(wide, "short", original, 5);
        file_name(wide, "exact", original, wide ? full_w : full_a);
        file_name(wide, "fits", original, (wide ? full_w : full_a) + 1);
        file_name(wide, "roomy", original, MAX_PATH - 1);
        file_name(wide, "process", NULL, MAX_PATH - 1);
        file_name(wide, "invalid-empty", (HMODULE)(ULONG_PTR)1, 0);
        file_name(wide, "invalid", (HMODULE)(ULONG_PTR)1, 5);
    }
    HMODULE process_ref = NULL;
    if (!GetModuleHandleExW(0, NULL, &process_ref) || process_ref != process) return 10;
    SetLastError(SENTINEL);
    BOOL process_released = FreeLibrary(process_ref);
    printf("process-release|%d|%lu\n", process_released != 0, GetLastError());
    HMODULE retained = NULL;
    if (!GetModuleHandleExW(0, FIXTURE_W, &retained) || retained != original || !FreeLibrary(original)) return 4;
    int live = GetModuleHandleW(FIXTURE_W) == retained;
    if (!FreeLibrary(retained)) return 5;
    printf("owned|%d|%d\n", live, GetModuleHandleW(FIXTURE_W) == NULL);
    original = LoadLibraryA(FIXTURE_A);
    if (!original || !GetModuleHandleExA(2, FIXTURE_A, &retained) || retained != original || !FreeLibrary(original)) return 6;
    printf("borrowed|%d\n", GetModuleHandleW(FIXTURE_W) == NULL);
    original = LoadLibraryW(FIXTURE_W);
    if (!original) return 7;
    symbol = GetProcAddress(original, "loader_fixture");
    if (!symbol) return 8;
    query("pinned-address", 1, 5, (const void *)(ULONG_PTR)symbol, original);
    query("pinned-name", 0, 1, FIXTURE_A, original);
    if (!FreeLibrary(original)) return 9;
    printf("pinned|%d|%d\n", GetModuleHandleW(FIXTURE_W) == original, GetProcAddress(original, "loader_fixture") == symbol);
    SetLastError(SENTINEL);
    BOOL pinned_released = FreeLibrary(original);
    printf("pinned-release|%d|%lu\n", pinned_released != 0, GetLastError());

    return 0;
}
#endif
