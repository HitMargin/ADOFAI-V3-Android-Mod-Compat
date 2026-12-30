#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <utility>

static const DWORD marker = 0x55aa;
static std::vector<std::pair<DWORD, DWORD>> localePages;

static void word(std::ofstream& output, WORD value)
{
    output.put(static_cast<char>(value));
    output.put(static_cast<char>(value >> 8));
}

static int predicate(bool wide, unsigned api, unsigned value)
{
    if (wide)
    {
        const wchar_t character = static_cast<wchar_t>(value);
        switch (api)
        {
            case 0: return IsCharAlphaW(character);
            case 1: return IsCharAlphaNumericW(character);
            case 2: return IsCharLowerW(character);
            default: return IsCharUpperW(character);
        }
    }
    const char character = static_cast<char>(value);
    switch (api)
    {
        case 0: return IsCharAlphaA(character);
        case 1: return IsCharAlphaNumericA(character);
        case 2: return IsCharLowerA(character);
        default: return IsCharUpperA(character);
    }
}

static bool tables(const char* path)
{
    std::ofstream output(path, std::ios::binary);
    output.write("NCT2", 4);
    for (DWORD category : {CT_CTYPE1, CT_CTYPE2, CT_CTYPE3})
    {
        for (unsigned value = 0; value < 65536; ++value)
        {
            const wchar_t character = static_cast<wchar_t>(value);
            WORD type = 0x5a5a;
            if (!GetStringTypeW(category, &character, 1, &type)) return false;
            word(output, type);
        }
    }
    for (bool wide : {true, false})
        for (unsigned value = 0; value < (wide ? 65536u : 256u); ++value)
            for (unsigned api = 0; api < 4; ++api)
            {
                uint32_t result = static_cast<uint32_t>(predicate(wide, api, value));
                word(output, static_cast<WORD>(result));
                word(output, static_cast<WORD>(result >> 16));
            }
    for (DWORD language = 0; language < 65536; ++language)
    {
        WORD type = 0;
        if (!GetStringTypeExW(language, CT_CTYPE1, L"A", 1, &type)) continue;
        for (DWORD sort = 0; sort < 16; ++sort)
        {
            LCID locale = language | sort << 16;
            if (sort != 0 && !GetStringTypeExW(locale, CT_CTYPE1, L"A", 1, &type)) continue;
            DWORD page = 0xffffffff;
            if (!GetLocaleInfoW(locale, LOCALE_IDEFAULTANSICODEPAGE | LOCALE_RETURN_NUMBER,
                reinterpret_cast<LPWSTR>(&page), sizeof(page) / sizeof(wchar_t))) page = 0xffffffff;
            localePages.emplace_back(locale, page);
        }
    }
    DWORD count = static_cast<DWORD>(localePages.size());
    word(output, static_cast<WORD>(count));
    word(output, static_cast<WORD>(count >> 16));
    for (const auto& entry : localePages)
    {
        word(output, static_cast<WORD>(entry.first));
        word(output, static_cast<WORD>(entry.first >> 16));
        word(output, static_cast<WORD>(entry.second));
        word(output, static_cast<WORD>(entry.second >> 16));
    }
    return output.good();
}

static int invoke(unsigned api, LCID locale, DWORD category, const void* text, int length, WORD* output, DWORD* exception)
{
    __try
    {
        switch (api)
        {
            case 0: return GetStringTypeW(category, static_cast<LPCWCH>(text), length, output);
            case 1: return GetStringTypeExW(locale, category, static_cast<LPCWCH>(text), length, output);
            case 2: return GetStringTypeA(locale, category, static_cast<LPCCH>(text), length, output);
            default: return GetStringTypeExA(locale, category, static_cast<LPCCH>(text), length, output);
        }
    }
    __except(EXCEPTION_EXECUTE_HANDLER)
    {
        *exception = GetExceptionCode();
        return -1;
    }
}

static void hexadecimal(const void* data, size_t size)
{
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (size_t index = 0; index < size; ++index) std::printf("%02x", static_cast<unsigned>(bytes[index]));
}

static void capture(unsigned api, LCID locale, DWORD category, const void* data, size_t size, int length, unsigned fixture, unsigned nulls)
{
    WORD output[32];
    std::fill(std::begin(output), std::end(output), static_cast<WORD>(0x5a5a));
    DWORD exception = 0;
    SetLastError(marker);
    int result = invoke(api, locale, category, (nulls & 1) ? nullptr : data, length, (nulls & 2) ? nullptr : output, &exception);
    DWORD error = GetLastError();
    const char* names[] = {"w", "ew", "a", "ea"};
    std::printf("%s/%lu/%lu/%d/%u/%u|", names[api], locale, category, length, fixture, nulls);
    hexadecimal(data, size);
    std::printf("|%d|%08lx|%08lx|", result, error, exception);
    hexadecimal(output, sizeof(output));
    std::puts("");
}

int main(int argc, char** argv)
{
    if (argc != 2 || !tables(argv[1]) || GetACP() != 65001) return 2;
    const std::vector<std::wstring> wide = {
        L"", L"Aa0! ", L"\t\r\n", L"\u00c9\u00e9\u00df\u0130\u0131\u0301", L"\u4e2d\u3042\ud55c",
        std::wstring{L'A', L'\0', L'B'}, L"\x2028\x200d\x200f\xfeff", L"\xd83d\xde00\xd800\xdc00\xdbff\xdfff", L"\xd800", L"\xdc00"
    };
    const std::vector<std::string> ansi = {
        "", "Aa0! ", "\t\r\n", "\xc3\x89\xc3\xa9\xc3\x9f", "\xe4\xb8\xad\xe3\x81\x82", std::string{'A', '\0', 'B'},
        "\x82\xa0\x81\x40", "\x80\x81\x9f\xff", "\xf0\x9f\x98\x80", "\xc0\xaf\xed\xa0\x80"
    };
    const std::vector<LCID> locales = {0, 0x400, 0x800, 0x409, 0x411, 0x804, 0x7f, 0x1000, 0xffffffff};
    const std::vector<DWORD> categories = {0, CT_CTYPE1, CT_CTYPE2, 3, CT_CTYPE3, 5, 7, 8, 0xffffffff};
    for (unsigned api = 0; api < 4; ++api)
    {
        for (LCID locale : locales)
        {
            if (api == 0 && locale != 0) continue;
            for (unsigned fixture = 0; fixture < wide.size(); ++fixture)
            {
                const bool unicode = api < 2;
                const void* data = unicode ? static_cast<const void*>(wide[fixture].c_str()) : static_cast<const void*>(ansi[fixture].c_str());
                size_t size = unicode ? (wide[fixture].size() + 1) * 2 : ansi[fixture].size() + 1;
                int count = static_cast<int>(unicode ? wide[fixture].size() : ansi[fixture].size());
                std::vector<int> lengths = {-2, -1, 0, 1, count, count + 1};
                std::sort(lengths.begin(), lengths.end());
                lengths.erase(std::unique(lengths.begin(), lengths.end()), lengths.end());
                for (DWORD category : categories)
                    for (int length : lengths) capture(api, locale, category, data, size, length, fixture, 0);
                if (locale == 0)
                    for (unsigned nulls : {1u, 2u, 3u})
                        for (int length : {-1, 0, 1}) capture(api, locale, CT_CTYPE1, data, size, length, fixture, nulls);
            }
        }
    }
    const unsigned char localeProbe[] = {0x41, 0xc3, 0x89, 0x82, 0xa0, 0x00};
    for (const auto& entry : localePages)
    {
        capture(2, entry.first, CT_CTYPE1, localeProbe, sizeof(localeProbe), -1, 10, 0);
        capture(1, entry.first, CT_CTYPE1, wide[1].c_str(), (wide[1].size() + 1) * 2, -1, 1, 0);
    }
    for (bool unicode : {true, false})
        for (unsigned value : {0u, 0x41u, 0x61u, 0x30u, 0xc3u, 0xa9u, 0x80u, 0xffu, 0x4e2du, 0xd800u, 0xffffu})
        {
            if (!unicode && value > 255) continue;
            for (unsigned api = 0; api < 4; ++api)
            {
                SetLastError(marker);
                int result = predicate(unicode, api, value);
                DWORD error = GetLastError();
                std::printf("p%s/%u/%u|%d|%08lx\n", unicode ? "w" : "a", api, value, result, error);
            }
        }
    return 0;
}
