#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <cstring>
#include <iostream>
#include <set>
#include <string>

static std::set<UINT> pages;
static std::string prefix;

static BOOL CALLBACK collect(wchar_t* value)
{
    wchar_t* end = nullptr;
    const unsigned long code = std::wcstoul(value, &end, 10);
    if (end == value || *end != L'\0') return FALSE;
    pages.insert(static_cast<UINT>(code));
    return TRUE;
}

static std::string hex(unsigned long value)
{
    char text[9];
    std::snprintf(text, sizeof(text), "%08lx", value);
    return text;
}

static std::string bytes(const unsigned char* value, size_t size)
{
    static const char digits[] = "0123456789abcdef";
    std::string result;
    for (size_t index = 0; index < size; ++index)
    {
        result += digits[value[index] >> 4];
        result += digits[value[index] & 15];
    }
    return result;
}

static void leads(UINT page, bool current)
{
    std::string values, errors;
    for (unsigned value = 0; value < 256; ++value)
    {
        SetLastError(0x55aa);
        const BOOL result = current ? IsDBCSLeadByte(static_cast<BYTE>(value)) : IsDBCSLeadByteEx(page, static_cast<BYTE>(value));
        const DWORD error = GetLastError();
        values += result ? '1' : '0';
        errors += hex(error);
    }
    std::cout << prefix << (current ? "lead-acp" : "lead-" + std::to_string(page)) << '|' << values << '|' << errors << '\n';
}

static void query(UINT code, bool collectInformation = true)
{
    std::cout << "# code-page " << code << std::endl;
    std::cout << "# validity " << code << std::endl;
    SetLastError(0x55aa);
    const BOOL valid = IsValidCodePage(code);
    const DWORD valid_error = GetLastError();
    std::cout << prefix << "valid-" << code << '|' << (valid ? 1 : 0) << '|' << hex(valid_error) << std::endl;
    if (!collectInformation) return;
    for (int repeat = 0; repeat < 2; ++repeat)
    {
        alignas(CPINFO) unsigned char information[24];
        std::memset(information, 0x5a, sizeof(information));
        std::cout << "# information " << code << std::endl;
        SetLastError(0x55aa);
        const BOOL success = GetCPInfo(code, reinterpret_cast<CPINFO*>(information));
        const DWORD error = GetLastError();
        std::cout << prefix << (repeat == 0 ? "info-" : "info-again-") << code << '|' << (success ? 1 : 0) << '|' << hex(error) << '|' << bytes(information, sizeof(information)) << std::endl;
    }
    std::cout << "# lead-byte " << code << std::endl;
    leads(code, false);
}

int main(int argc, char** argv)
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    if (argc == 2 && std::strcmp(argv[1], "--enumerate") == 0)
    {
        if (!EnumSystemCodePagesW(collect, CP_SUPPORTED)) return 1;
        for (UINT code : {0u,1u,2u,3u,42u,1200u,1201u,12000u,12001u,65000u,65001u,99999u,0xffffffffu}) pages.insert(code);
        for (UINT code : pages) std::cout << code << '\n';
        return 0;
    }
    if (argc == 3 && std::strcmp(argv[1], "--page") == 0)
    {
        char* end = nullptr;
        const unsigned long code = std::strtoul(argv[2], &end, 10);
        if (end == argv[2] || *end != '\0') return 2;
        query(static_cast<UINT>(code));
        return 0;
    }
    if (argc >= 3 && (std::strcmp(argv[1], "--sequence") == 0 ||
        std::strcmp(argv[1], "--info-initialization") == 0 || std::strcmp(argv[1], "--lead-initialization") == 0))
    {
        const bool sequence = std::strcmp(argv[1], "--sequence") == 0;
        if (std::strcmp(argv[1], "--lead-initialization") == 0)
        {
            prefix = "initial/";
            leads(static_cast<UINT>(std::strtoul(argv[2], nullptr, 10)), false);
        }
        for (int pass = 0; pass < (sequence ? 6 : 1); ++pass)
        {
            prefix = sequence ? "pass-" + std::to_string(pass) + "/" : "";
            for (int index = 2; index < argc; ++index)
            {
                const bool information = argv[index][0] != 'v';
                char* input = argv[index] + (information ? 0 : 1);
                char* end = nullptr;
                const unsigned long code = std::strtoul(input, &end, 10);
                if (end == input || *end != '\0') return 2;
                query(static_cast<UINT>(code), information);
            }
            leads(0, true);
        }
        return 0;
    }
    if (argc == 2 && std::strcmp(argv[1], "--acp") == 0)
    {
        leads(0, true);
        return 0;
    }
    return 2;
}
