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

static void information(UINT page, DWORD flags, bool wide, int repeat, bool full)
{
    alignas(CPINFOEXW) unsigned char buffer[sizeof(CPINFOEXW) + 4];
    std::memset(buffer, 0x5a, sizeof(buffer));
    SetLastError(0x55aa);
    const BOOL success = wide ? GetCPInfoExW(page, flags, reinterpret_cast<CPINFOEXW*>(buffer)) :
        GetCPInfoExA(page, flags, reinterpret_cast<CPINFOEXA*>(buffer));
    const DWORD error = GetLastError();
    std::cout << prefix << (wide ? "exw-" : "exa-") << page << '-' << flags << '-' << repeat << '|'
        << (success ? 1 : 0) << '|' << hex(error);
    if (full) std::cout << '|' << bytes(buffer, (wide ? sizeof(CPINFOEXW) : sizeof(CPINFOEXA)) + 4);
    std::cout << std::endl;
}

static void query(UINT page)
{
    std::cout << "# extended-information " << page << std::endl;
    information(page, 0, true, 0, true);
    information(page, 0, true, 1, true);
    information(page, 0, false, 0, true);
    for (DWORD flags : {1ul, 0xfffffffful})
    {
        information(page, flags, true, 0, true);
        information(page, flags, false, 0, true);
    }
}

static void basic(UINT page, bool lead)
{
    alignas(CPINFO) unsigned char buffer[sizeof(CPINFO) + 4];
    std::memset(buffer, 0x5a, sizeof(buffer));
    SetLastError(0x55aa);
    const BOOL success = lead ? IsDBCSLeadByteEx(page, 0x81) : GetCPInfo(page, reinterpret_cast<CPINFO*>(buffer));
    const DWORD error = GetLastError();
    std::cout << prefix << (lead ? "lead-" : "info-") << page << '|' << (success ? 1 : 0) << '|' << hex(error);
    if (!lead) std::cout << '|' << bytes(buffer, sizeof(buffer));
    std::cout << std::endl;
}

int main(int argc, char** argv)
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    if (argc == 5 && std::strcmp(argv[1], "--state") == 0)
    {
        const std::string api = argv[2];
        const UINT page = static_cast<UINT>(std::strtoul(argv[3], nullptr, 10));
        const DWORD flags = static_cast<DWORD>(std::strtoul(argv[4], nullptr, 10));
        prefix = "first/";
        if (api == "info" || api == "lead") basic(page, api == "lead");
        else information(page, flags, api == "exw", 0, true);
        int index = 0;
        for (UINT code : {1252u, 65001u, 932u, 1147u, 20949u, 57002u, 50220u, 54936u})
        {
            prefix = "step-" + std::to_string(index++) + "/";
            basic(code, false);
            basic(code, true);
            information(code, 0, false, 0, true);
            information(code, 0, true, 0, true);
        }
        return 0;
    }
    if (argc == 2 && std::strcmp(argv[1], "--enumerate") == 0)
    {
        if (!EnumSystemCodePagesW(collect, CP_SUPPORTED)) return 1;
        for (UINT page : {0u,1u,2u,3u,42u,1200u,1201u,12000u,12001u,65000u,65001u,99999u,0xffffffffu}) pages.insert(page);
        for (UINT page : pages) std::cout << page << '\n';
        return 0;
    }
    if (argc == 3 && std::strcmp(argv[1], "--page") == 0)
    {
        query(static_cast<UINT>(std::strtoul(argv[2], nullptr, 10)));
        return 0;
    }
    if (argc >= 3 && std::strcmp(argv[1], "--sequence") == 0)
    {
        for (int pass = 0; pass < 6; ++pass)
        {
            prefix = "pass-" + std::to_string(pass) + "/";
            for (int index = 2; index < argc; ++index) query(static_cast<UINT>(std::strtoul(argv[index], nullptr, 10)));
        }
        return 0;
    }
    if (argc >= 4 && std::strcmp(argv[1], "--initialization") == 0)
    {
        const UINT page = static_cast<UINT>(std::strtoul(argv[3], nullptr, 10));
        const std::string api = argv[2];
        if (api == "info")
        {
            CPINFO buffer;
            SetLastError(0x55aa);
            const BOOL success = GetCPInfo(page, &buffer);
            const DWORD error = GetLastError();
            std::cout << "initial/info-" << page << '|' << (success ? 1 : 0) << '|' << hex(error) << std::endl;
        }
        else if (api == "lead")
        {
            SetLastError(0x55aa);
            const BOOL success = IsDBCSLeadByteEx(page, 0);
            const DWORD error = GetLastError();
            std::cout << "initial/lead-" << page << '|' << (success ? 1 : 0) << '|' << hex(error) << std::endl;
        }
        else information(page, 0, api == "exw", 0, false);
        for (int index = 3; index < argc; ++index)
        {
            const UINT code = static_cast<UINT>(std::strtoul(argv[index], nullptr, 10));
            information(code, 0, true, 0, false);
            information(code, 0, false, 0, false);
        }
        return 0;
    }
    return 2;
}
