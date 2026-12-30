#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <string>
#include <vector>

static const DWORD marker = 0x55aa;

static const BYTE* invoke(unsigned api, WORD code, DWORD flags, const BYTE* begin, const BYTE* current, DWORD* exception)
{
    __try
    {
        switch (api)
        {
            case 0: return reinterpret_cast<const BYTE*>(CharNextA(reinterpret_cast<LPCSTR>(current)));
            case 1: return reinterpret_cast<const BYTE*>(CharPrevA(reinterpret_cast<LPCSTR>(begin), reinterpret_cast<LPCSTR>(current)));
            case 2: return reinterpret_cast<const BYTE*>(CharNextExA(code, reinterpret_cast<LPCSTR>(current), flags));
            case 3: return reinterpret_cast<const BYTE*>(CharPrevExA(code, reinterpret_cast<LPCSTR>(begin), reinterpret_cast<LPCSTR>(current), flags));
            case 4: return reinterpret_cast<const BYTE*>(CharNextW(reinterpret_cast<LPCWSTR>(current)));
            default: return reinterpret_cast<const BYTE*>(CharPrevW(reinterpret_cast<LPCWSTR>(begin), reinterpret_cast<LPCWSTR>(current)));
        }
    }
    __except(EXCEPTION_EXECUTE_HANDLER) { *exception = GetExceptionCode(); return nullptr; }
}

static void row(unsigned api, WORD code, DWORD flags, const std::vector<BYTE>& input, int start, int current, unsigned mode)
{
    BYTE allocation[128];
    for (BYTE& value : allocation) value = 0x7e;
    BYTE* data = allocation + 32;
    for (size_t index = 0; index < input.size(); index++) data[index] = input[index];
    const BYTE* begin = data + start;
    const BYTE* pointer = data + current;
    if (mode == 1 || mode == 5) begin = nullptr;
    if (mode == 2 || mode == 5) pointer = nullptr;
    if (mode == 3) begin = reinterpret_cast<const BYTE*>(static_cast<ULONG_PTR>(1));
    if (mode == 4) pointer = reinterpret_cast<const BYTE*>(static_cast<ULONG_PTR>(1));
    DWORD exception = 0;
    SetLastError(marker);
    const BYTE* result = invoke(api, code, flags, begin, pointer, &exception);
    DWORD error = GetLastError();
    std::printf("n/%u/%u/%08lx/%d/%d/%u/", api, static_cast<unsigned>(code), static_cast<unsigned long>(flags), start, current, mode);
    for (BYTE value : input) std::printf("%02x", value);
    std::printf("|");
    intptr_t difference = reinterpret_cast<intptr_t>(result) - reinterpret_cast<intptr_t>(data);
    if (result == nullptr) std::printf("null");
    else if (difference >= -32 && difference <= 96) std::printf("b%lld", static_cast<long long>(difference));
    else std::printf("p%016llx", static_cast<unsigned long long>(reinterpret_cast<ULONG_PTR>(result)));
    std::printf("|%lu|%08lx\n", static_cast<unsigned long>(error), static_cast<unsigned long>(exception));
}

static std::vector<BYTE> wide(const std::vector<WORD>& input)
{
    std::vector<BYTE> bytes;
    for (WORD value : input) { bytes.push_back(static_cast<BYTE>(value)); bytes.push_back(static_cast<BYTE>(value >> 8)); }
    return bytes;
}

static void information(WORD code)
{
    SetLastError(marker);
    BOOL lead = IsDBCSLeadByteEx(code, 0x81);
    DWORD error = GetLastError();
    std::printf("lead/%u|%d|%lu\n", static_cast<unsigned>(code), lead, static_cast<unsigned long>(error));
    CPINFO information;
    SetLastError(marker);
    BOOL result = GetCPInfo(code, &information);
    error = GetLastError();
    std::printf("info/%u|%d|%lu\n", static_cast<unsigned>(code), result, static_cast<unsigned long>(error));
}

static int tables(const char* path)
{
    FILE* output = nullptr;
    if (fopen_s(&output, path, "wb") != 0 || output == nullptr) return 3;
    const BYTE header[] = {'N', 'P', 'N', '1'};
    std::fwrite(header, 1, sizeof(header), output);
    for (unsigned value = 0; value < 65536; value++)
    {
        WCHAR text[] = {0x61, static_cast<WCHAR>(value), 0x62, 0};
        SetLastError(marker);
        ptrdiff_t next = CharNextW(text) - text;
        DWORD nextError = GetLastError();
        SetLastError(marker);
        ptrdiff_t previous = CharPrevW(text, text + 2) - text;
        DWORD previousError = GetLastError();
        if (next < -16 || next > 16 || previous < -16 || previous > 16 ||
            nextError != marker || previousError != marker) { std::fclose(output); return 4; }
        std::fputc(static_cast<BYTE>(next + 16), output);
        std::fputc(static_cast<BYTE>(previous + 16), output);
    }
    return std::fclose(output) == 0 ? 0 : 5;
}

int main(int argc, char** argv)
{
    if (argc == 3 && std::string(argv[1]) == "--tables") return tables(argv[2]);
    if (argc == 3 && std::string(argv[1]) == "--state")
    {
        WORD code = static_cast<WORD>(std::strtoul(argv[2], nullptr, 10));
        row(2, code, 0, {0x81, 0x40, 0}, 0, 0, 0);
        information(code);
        row(3, code, 0, {0x81, 0x40, 0}, 0, 2, 0);
        information(code);
        return 0;
    }
    if (GetACP() != CP_UTF8) return 2;
    const WORD pages[] = {0, 1, 2, 3, 42, 437, 932, 936, 949, 950, 1361, 1252, 65000, 65001, 50220, 54936, 65535};
    const DWORD flags[] = {0, 1, 0x100, 0xffffffff};
    const std::vector<std::vector<BYTE>> narrow = {
        {0}, {0x61, 0}, {0x61, 0x62, 0}, {0x61, 0, 0x62, 0},
        {0x81, 0x40, 0}, {0x81, 0x81, 0x40, 0}, {0x81, 0, 0},
        {0x81, 0x7f, 0}, {0x81, 0xff, 0}, {0xff, 0x41, 0},
        {0xc3, 0xa9, 0}, {0xe4, 0xb8, 0xad, 0}, {0xf0, 0x9f, 0x98, 0x80, 0},
        {0x61, 0xcc, 0x81, 0}, {0xc0, 0xaf, 0}, {0xed, 0xa0, 0x80, 0},
        {0x81, 0x30, 0x81, 0x30, 0}, {0x80, 0, 0x81, 0x40, 0}
    };
    for (unsigned api : {0u, 1u, 2u, 3u})
    {
        for (WORD code : pages)
        {
            if (api < 2 && code != 0) continue;
            for (DWORD flag : flags)
            {
                if (api < 2 && flag != 0) continue;
                for (const auto& input : narrow)
                    for (int start : {0, 1, 2, static_cast<int>(input.size()) + 1})
                        for (int current = -1; current <= static_cast<int>(input.size()); current++)
                            row(api, code, flag, input, start, current, 0);
            }
        }
    }
    for (WORD code : {static_cast<WORD>(0), static_cast<WORD>(932), static_cast<WORD>(936), static_cast<WORD>(949), static_cast<WORD>(950), static_cast<WORD>(1361), static_cast<WORD>(65001), static_cast<WORD>(65535)})
        for (unsigned lead = 0; lead < 256; lead++)
            for (unsigned trail : {0u, 0x40u, 0xffu})
            {
                std::vector<BYTE> input = {static_cast<BYTE>(lead), static_cast<BYTE>(trail), 0};
                row(2, code, 0, input, 0, 0, 0);
                row(3, code, 0, input, 0, 1, 0);
                row(3, code, 0, input, 0, 2, 0);
            }
    const std::vector<std::vector<WORD>> unicode = {
        {0}, {0x61, 0}, {0x61, 0, 0x62, 0}, {0x61, 0x301, 0},
        {0xd83d, 0xde00, 0}, {0xd800, 0}, {0xdc00, 0}, {0xd800, 0x61, 0},
        {0xd800, 0xd800, 0xdc00, 0}, {0xffff, 0x4e2d, 0}, {0x301, 0x302, 0}, {0x61, 0x301, 0x302, 0x62, 0},
        {0, 0x301, 0x62, 0}, {0x301, 0x61, 0}, {0x61, 0x200d, 0x301, 0x62, 0}
    };
    for (unsigned api : {4u, 5u})
        for (const auto& text : unicode)
        {
            auto input = wide(text);
            for (int start : {0, 1, 2, static_cast<int>(input.size()) + 2})
                for (int current = -2; current <= static_cast<int>(input.size()); current++)
                    row(api, 0, 0, input, start, current, 0);
        }
    // Exercise byte-misaligned ranges independently of the full aligned UTF-16 table.
    for (WORD value : {static_cast<WORD>(0), static_cast<WORD>(1), static_cast<WORD>(0x7f),
        static_cast<WORD>(0x80), static_cast<WORD>(0xff), static_cast<WORD>(0x100),
        static_cast<WORD>(0x301), static_cast<WORD>(0x61), static_cast<WORD>(0xd800),
        static_cast<WORD>(0xdc00), static_cast<WORD>(0xffff)})
    {
        auto input = wide({value, 0x61, 0x301, 0});
        for (int start : {0, 1, 2, 3, 4})
            for (int current : {start + 1, start + 2, start + 3})
                row(5, 0, 0, input, start, current, 0);
    }
    for (unsigned api = 0; api < 6; api++)
        for (unsigned mode = 1; mode <= 5; mode++)
            for (int start : {0, 2})
                row(api, 932, 0xffffffff, {0x61, 0x62, 0, 0}, start, 1, mode);
    return 0;
}
