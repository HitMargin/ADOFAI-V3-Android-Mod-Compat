#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdio>

static void Capture(const char* label, HANDLE process, LPCVOID address, SIZE_T size)
{
    SetLastError(0x55aa);
    BOOL result = FlushInstructionCache(process, address, size);
    DWORD error = GetLastError();
    std::printf("%s|%d|%lu\n", label, result ? 1 : 0, static_cast<unsigned long>(error));
}

int main()
{
    SYSTEM_INFO systemInfo{};
    GetSystemInfo(&systemInfo);
    SIZE_T pageSize = systemInfo.dwPageSize;
    LPVOID executable = VirtualAlloc(nullptr, pageSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!executable) {
        std::printf("allocation-failure|0|%lu\n", static_cast<unsigned long>(GetLastError()));
        return 2;
    }

    Capture("current-null-zero", GetCurrentProcess(), nullptr, 0);
    Capture("current-null-one", GetCurrentProcess(), nullptr, 1);
    Capture("current-null-page", GetCurrentProcess(), nullptr, pageSize);
    Capture("current-address-zero", GetCurrentProcess(), executable, 0);
    Capture("current-address-one", GetCurrentProcess(), executable, 1);
    Capture("current-address-page", GetCurrentProcess(), executable, pageSize);
    Capture("null-process-null-zero", nullptr, nullptr, 0);
    Capture("null-process-address-page", nullptr, executable, pageSize);
    Capture("invalid-process-null-zero", reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(0x1234)), nullptr, 0);
    Capture("current-invalid-address-page", GetCurrentProcess(), reinterpret_cast<LPCVOID>(static_cast<ULONG_PTR>(1)), pageSize);

    if (!VirtualFree(executable, 0, MEM_RELEASE)) return 3;
    return 0;
}
