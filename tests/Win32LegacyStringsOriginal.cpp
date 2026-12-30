#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <vector>

static const DWORD marker = 0x55aa;

static intptr_t invoke(unsigned api, const BYTE* source, BYTE* destination, int count, DWORD* exception)
{
    __try
    {
        switch (api)
        {
            case 0: return lstrlenA(reinterpret_cast<LPCSTR>(source));
            case 1: return lstrlenW(reinterpret_cast<LPCWSTR>(source));
            case 2: return reinterpret_cast<intptr_t>(lstrcpyA(reinterpret_cast<LPSTR>(destination), reinterpret_cast<LPCSTR>(source)));
            case 3: return reinterpret_cast<intptr_t>(lstrcpyW(reinterpret_cast<LPWSTR>(destination), reinterpret_cast<LPCWSTR>(source)));
            case 4: return reinterpret_cast<intptr_t>(lstrcpynA(reinterpret_cast<LPSTR>(destination), reinterpret_cast<LPCSTR>(source), count));
            case 5: return reinterpret_cast<intptr_t>(lstrcpynW(reinterpret_cast<LPWSTR>(destination), reinterpret_cast<LPCWSTR>(source), count));
            case 6: return reinterpret_cast<intptr_t>(lstrcatA(reinterpret_cast<LPSTR>(destination), reinterpret_cast<LPCSTR>(source)));
            default: return reinterpret_cast<intptr_t>(lstrcatW(reinterpret_cast<LPWSTR>(destination), reinterpret_cast<LPCWSTR>(source)));
        }
    }
    __except(EXCEPTION_EXECUTE_HANDLER) { *exception = GetExceptionCode(); return 0; }
}

static void row(unsigned api, int count, const std::vector<WORD>& text, unsigned alignment, unsigned mode)
{
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    size_t page = system.dwPageSize;
    BYTE* allocation = static_cast<BYTE*>(VirtualAlloc(nullptr, page * 3, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (allocation == nullptr) std::exit(3);
    DWORD old = 0;
    if (!VirtualProtect(allocation, page, PAGE_NOACCESS, &old) || !VirtualProtect(allocation + page * 2, page, PAGE_NOACCESS, &old)) std::exit(4);
    BYTE* middle = allocation + page;
    BYTE* data = middle + page / 2;
    BYTE* edge = middle + page;
    for (unsigned index = 0; index < 256; index++) data[index] = 0x7e;
    for (unsigned index = 0; index < 16; index++) edge[-16 + static_cast<int>(index)] = 0x6d;
    unsigned unit = (api & 1) ? 2u : 1u;
    BYTE* destination = data + alignment;
    const BYTE* source = data + 64 + alignment;
    destination[0] = 'x'; destination[unit] = 'y'; destination[unit * 2] = 0;
    if (unit == 2) { destination[1] = 0; destination[3] = 0; destination[5] = 0; }
    for (size_t index = 0; index < text.size(); index++)
    {
        data[64 + alignment + index * unit] = static_cast<BYTE>(text[index]);
        if (unit == 2) data[65 + alignment + index * unit] = static_cast<BYTE>(text[index] >> 8);
    }
    if (mode == 1 || mode == 3) source = nullptr;
    if (mode == 2 || mode == 3) destination = nullptr;
    if (mode == 4) source = reinterpret_cast<const BYTE*>(static_cast<ULONG_PTR>(1));
    if (mode == 5) destination = reinterpret_cast<BYTE*>(static_cast<ULONG_PTR>(1));
    if (mode == 7) source = edge - 1;
    if (mode == 8) source = edge;
    if (mode == 9) destination = edge - 1;
    if (mode == 10) destination = edge;
    if (mode == 11) source = edge - 16;
    if (mode == 12) source = reinterpret_cast<const BYTE*>(~static_cast<ULONG_PTR>(0));
    if (mode == 13) destination = reinterpret_cast<BYTE*>(~static_cast<ULONG_PTR>(0));
    if (mode == 6 && !VirtualProtect(middle, page, PAGE_READONLY, &old)) std::exit(5);
    DWORD exception = 0;
    SetLastError(marker);
    intptr_t result = invoke(api, source, destination, count, &exception);
    DWORD error = GetLastError();
    if (mode == 6 && !VirtualProtect(middle, page, PAGE_READWRITE, &old)) std::exit(6);
    std::printf("s/%u/%d/%u/%u/", api, count, alignment, mode);
    for (WORD value : text) std::printf("%04x", static_cast<unsigned>(value));
    if (api < 2) std::printf("|i%lld", static_cast<long long>(result));
    else if (result == 0) std::printf("|null");
    else if (result == reinterpret_cast<intptr_t>(destination)) std::printf("|destination");
    else if (result == reinterpret_cast<intptr_t>(source)) std::printf("|source");
    else std::printf("|p%016llx", static_cast<unsigned long long>(result));
    std::printf("|%lu|%08lx|", static_cast<unsigned long>(error), static_cast<unsigned long>(exception));
    for (unsigned index = 0; index < 256; index++) std::printf("%02x", data[index]);
    for (int index = -16; index < 0; index++) std::printf("%02x", edge[index]);
    std::printf("\n");
    VirtualFree(allocation, 0, MEM_RELEASE);
}

int main()
{
    const std::vector<std::vector<WORD>> inputs = {
        {0}, {'a',0}, {'a','b','c','d',0}, {'a',0,'b',0}, {0x81,0x40,'a',0},
        {0xc3,0xa9,'a',0}, {0xd83d,0xde00,0x301,'b',0}, {0xffff,0xdc00,'x',0}
    };
    for (unsigned api = 0; api < 8; api++)
    for (const auto& input : inputs)
    for (unsigned alignment = 0; alignment < 2; alignment++)
    {
        const std::vector<int> counts = api == 4 || api == 5 ? std::vector<int>{INT_MIN,-1,0,1,2,3,5,8,9,INT_MAX} : std::vector<int>{3};
        for (int count : counts)
        for (unsigned mode = 0; mode < 14; mode++) row(api, count, input, alignment, mode);
    }
    return 0;
}
