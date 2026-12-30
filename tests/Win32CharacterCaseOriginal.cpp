#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>
#include <utility>

static const DWORD marker = 0x55aa;

static void dword(std::ofstream& output, DWORD value)
{
    for (unsigned index = 0; index < 4; index++) output.put(static_cast<char>(value >> (index * 8)));
}

static ULONG_PTR character(unsigned api, ULONG_PTR value, DWORD* exception)
{
    __try
    {
        switch (api)
        {
            case 0: return reinterpret_cast<ULONG_PTR>(CharUpperW(reinterpret_cast<LPWSTR>(value)));
            case 1: return reinterpret_cast<ULONG_PTR>(CharLowerW(reinterpret_cast<LPWSTR>(value)));
            case 2: return reinterpret_cast<ULONG_PTR>(CharUpperA(reinterpret_cast<LPSTR>(value)));
            default: return reinterpret_cast<ULONG_PTR>(CharLowerA(reinterpret_cast<LPSTR>(value)));
        }
    }
    __except(EXCEPTION_EXECUTE_HANDLER) { *exception = GetExceptionCode(); return 0; }
}

static ULONG_PTR convert(unsigned api, void* buffer, DWORD length, DWORD* exception)
{
    __try
    {
        switch (api)
        {
            case 0: return reinterpret_cast<ULONG_PTR>(CharUpperW(static_cast<LPWSTR>(buffer)));
            case 1: return reinterpret_cast<ULONG_PTR>(CharLowerW(static_cast<LPWSTR>(buffer)));
            case 2: return reinterpret_cast<ULONG_PTR>(CharUpperA(static_cast<LPSTR>(buffer)));
            case 3: return reinterpret_cast<ULONG_PTR>(CharLowerA(static_cast<LPSTR>(buffer)));
            case 4: return CharUpperBuffW(static_cast<LPWSTR>(buffer), length);
            case 5: return CharLowerBuffW(static_cast<LPWSTR>(buffer), length);
            case 6: return CharUpperBuffA(static_cast<LPSTR>(buffer), length);
            default: return CharLowerBuffA(static_cast<LPSTR>(buffer), length);
        }
    }
    __except(EXCEPTION_EXECUTE_HANDLER) { *exception = GetExceptionCode(); return 0; }
}

static void vector(unsigned api, const std::vector<BYTE>& input, DWORD length, unsigned mode)
{
    BYTE buffer[96];
    for (unsigned index = 0; index < sizeof(buffer); index++) buffer[index] = 0x7e;
    for (size_t index = 0; index < input.size(); index++) buffer[index] = input[index];
    void* pointer = mode == 1 ? nullptr : mode == 2 ? reinterpret_cast<void*>(static_cast<ULONG_PTR>(1)) : buffer;
    DWORD exception = 0;
    SetLastError(marker);
    ULONG_PTR result = convert(api, pointer, length, &exception);
    DWORD error = GetLastError();
    if (api < 4 && result == reinterpret_cast<ULONG_PTR>(buffer)) result = 1;
    std::printf("v/%u/%08lx/%u/", api, static_cast<unsigned long>(length), mode);
    for (BYTE value : input) std::printf("%02x", value);
    std::printf("|%016llx|%lu|%08lx|", static_cast<unsigned long long>(result), static_cast<unsigned long>(error), static_cast<unsigned long>(exception));
    for (BYTE value : buffer) std::printf("%02x", value);
    std::printf("\n");
}

static std::vector<BYTE> wide(const std::vector<WORD>& input)
{
    std::vector<BYTE> result;
    for (WORD value : input) { result.push_back(static_cast<BYTE>(value)); result.push_back(static_cast<BYTE>(value >> 8)); }
    return result;
}

static void supplementary(std::ofstream& output, bool upper)
{
    std::vector<wchar_t> buffer(0x200000);
    for (unsigned index = 0; index < 0x100000; index++)
    {
        buffer[index * 2] = static_cast<wchar_t>(0xd800 + (index >> 10));
        buffer[index * 2 + 1] = static_cast<wchar_t>(0xdc00 + (index & 1023));
    }
    SetLastError(marker);
    DWORD count = upper ? CharUpperBuffW(buffer.data(), static_cast<DWORD>(buffer.size())) : CharLowerBuffW(buffer.data(), static_cast<DWORD>(buffer.size()));
    DWORD error = GetLastError();
    std::vector<std::pair<DWORD, DWORD>> changed;
    for (unsigned index = 0; index < 0x100000; index++)
    {
        DWORD before = (0xd800u + (index >> 10)) | ((0xdc00u + (index & 1023)) << 16);
        DWORD after = static_cast<WORD>(buffer[index * 2]) | (static_cast<DWORD>(static_cast<WORD>(buffer[index * 2 + 1])) << 16);
        if (before != after) changed.emplace_back(before, after);
    }
    dword(output, count);
    dword(output, error);
    dword(output, static_cast<DWORD>(changed.size()));
    for (const auto& item : changed) { dword(output, item.first); dword(output, item.second); }
}

static void stateSingle(const char* phase, unsigned api, unsigned value)
{
    DWORD exception = 0;
    SetLastError(marker);
    ULONG_PTR result = character(api, value, &exception);
    std::printf("%s/%u/%u|%016llx|%lu|%08lx\n", phase, api, value,
        static_cast<unsigned long long>(result), static_cast<unsigned long>(GetLastError()), static_cast<unsigned long>(exception));
}

static DWORD WINAPI stateThread(void*)
{
    stateSingle("thread", 0, 0xd800);
    stateSingle("thread", 1, 0xdc00);
    return 0;
}

int main(int argc, char** argv)
{
    if (argc == 4 && std::string(argv[1]) == "--state")
    {
        unsigned api = static_cast<unsigned>(std::strtoul(argv[2], nullptr, 10));
        unsigned pair = static_cast<unsigned>(std::strtoul(argv[3], nullptr, 10));
        bool isWide = api == 0 || api == 1 || api == 4 || api == 5;
        std::vector<BYTE> input = isWide ? wide(pair ? std::vector<WORD>{0xd801, 0xdc28, 0} : std::vector<WORD>{0xd800, 0}) :
            pair ? std::vector<BYTE>{0xf0, 0x90, 0x90, 0xa8, 0} : std::vector<BYTE>{0xed, 0xa0, 0x80, 0};
        std::printf("first/%u/%u/", api, pair);
        vector(api, input, isWide ? (pair ? 2u : 1u) : (pair ? 4u : 3u), 0);
        stateSingle("main", 0, 0xd800);
        stateSingle("main", 1, 0xdc00);
        HANDLE thread = CreateThread(nullptr, 0, stateThread, nullptr, 0, nullptr);
        if (thread == nullptr || WaitForSingleObject(thread, 10000) != WAIT_OBJECT_0) return 5;
        CloseHandle(thread);
        return 0;
    }
    if (argc == 4 && std::string(argv[1]) == "--single")
    {
        unsigned api = static_cast<unsigned>(std::strtoul(argv[2], nullptr, 10));
        unsigned value = static_cast<unsigned>(std::strtoul(argv[3], nullptr, 10));
        DWORD exception = 0;
        SetLastError(marker);
        ULONG_PTR result = character(api, value, &exception);
        DWORD error = GetLastError();
        std::printf("cold/%u/%u|%016llx|%lu|%08lx\n", api, value, static_cast<unsigned long long>(result), static_cast<unsigned long>(error), static_cast<unsigned long>(exception));
        return exception == 0 ? 0 : 3;
    }
    if (argc != 2 || GetACP() != CP_UTF8) return 2;
    for (unsigned api = 0; api < 4; api++)
    {
        DWORD exception = 0;
        character(api, 0, &exception);
        if (exception != 0) return 3;
    }
    std::ofstream output(argv[1], std::ios::binary);
    output.write("NCM1", 4);
    for (unsigned api = 0; api < 4; api++)
        for (unsigned value = 0; value < 65536; value++)
        {
            DWORD exception = 0;
            SetLastError(marker);
            ULONG_PTR result = character(api, value, &exception);
            DWORD error = GetLastError();
            if (exception != 0) return 3;
            dword(output, static_cast<DWORD>(result));
            dword(output, static_cast<DWORD>(static_cast<ULONGLONG>(result) >> 32));
            dword(output, error);
        }
    supplementary(output, true);
    supplementary(output, false);
    for (unsigned api = 4; api < 6; api++)
    {
        std::vector<wchar_t> buffer(65536);
        for (unsigned index = 0; index < buffer.size(); index++) buffer[index] = static_cast<wchar_t>(index);
        SetLastError(marker);
        DWORD count = api == 4 ? CharUpperBuffW(buffer.data(), static_cast<DWORD>(buffer.size())) : CharLowerBuffW(buffer.data(), static_cast<DWORD>(buffer.size()));
        DWORD error = GetLastError();
        dword(output, count);
        dword(output, error);
        for (wchar_t value : buffer) { output.put(static_cast<char>(value)); output.put(static_cast<char>(static_cast<WORD>(value) >> 8)); }
    }
    output.close();
    if (!output) return 4;
    const std::vector<std::vector<BYTE>> ansi = {
        {0}, {'a', 'Z', '0', 0}, {'a', 0, 'B', 0},
        {0xc3, 0xa9, 0xc3, 0x80, 0}, {0xc3, 0x9f, 0}, {0xc4, 0xb1, 0xc4, 0xb0, 0},
        {0xc8, 0xbf, 0xe2, 0xb1, 0xbe, 0}, {0xf0, 0x90, 0x90, 0xa8, 0},
        {0x80, 0}, {0xc3, 0}, {0xff, 0xfe, 0}, {0xc0, 0xaf, 0},
        {0xed, 0xa0, 0x80, 0}, {0xef, 0xbf, 0xbd, 0}, {'a', 0xc3, 0xa9, 'B', 0}
    };
    const std::vector<std::vector<WORD>> unicode = {
        {0}, {'a', 'Z', '0', 0}, {'a', 0, 'B', 0}, {0xe9, 0xc0, 0}, {0xdf, 0},
        {0x131, 0x130, 0x69, 0x49, 0}, {0x23f, 0x2c7e, 0},
        {0xd801, 0xdc28, 0xd801, 0xdc00, 0}, {0xd800, 0}, {0xdc00, 0},
        {0xd800, 'a', 0xdc00, 0}, {0x1f80, 0x1f88, 0}, {0x3c2, 0x3c3, 0x3a3, 0},
        {0xfb00, 0xfb03, 0x149, 0x17f, 0}, {0xff41, 0x24d0, 0x2170, 0}
    };
    for (unsigned api = 0; api < 8; api++)
    {
        const bool isWide = (api & 2) == 0;
        for (size_t index = 0; index < ansi.size(); index++)
        {
            std::vector<BYTE> bytes = isWide ? wide(unicode[index]) : ansi[index];
            if (api < 4) vector(api, bytes, 0, 0);
            else
            {
                DWORD count = static_cast<DWORD>(isWide ? bytes.size() / 2 : bytes.size());
                const DWORD lengths[] = {0, 1, 2, count - 1, count, count + 1};
                for (DWORD length : lengths) vector(api, bytes, length, 0);
            }
        }
        for (DWORD length : {0u, 1u, 2u, 0xffffffffu}) vector(api, {0, 0}, length, 1);
        if (api >= 4)
            for (DWORD length : {0u, 1u, 2u}) vector(api, {0, 0}, length, 2);
    }
    return 0;
}
