#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cwchar>

struct Input {
    const char* name;
    const wchar_t* source;
    int sourceCount;
    const wchar_t* value;
    int valueCount;
    BOOL ignoreCase;
};

static void printText(const wchar_t* text, int count)
{
    if (text == nullptr) {
        std::printf("null");
        return;
    }
    const size_t length = count > 0 ? static_cast<size_t>(count) : std::wcslen(text);
    for (size_t i = 0; i < length; ++i)
        std::printf("%04x", static_cast<unsigned>(text[i]));
}

static void printResult(const char* api, const Input& input, DWORD flags, int result, DWORD error)
{
    std::printf("%s|%s|%lu|%d|%d|%d|", api, input.name, flags, input.sourceCount, input.valueCount, input.ignoreCase);
    printText(input.source, input.sourceCount);
    std::printf("|");
    printText(input.value, input.valueCount);
    std::printf("|%d|%lu\n", result, error);
}

int main()
{
    const wchar_t high[] = { 0xd801, 0 };
    const wchar_t low[] = { 0xdc28, 0 };
    const Input cases[] = {
        { "case-sensitive", L"A", -1, L"a", -1, FALSE },
        { "case-insensitive", L"A", -1, L"a", -1, TRUE },
        { "case-flag-two", L"A", -1, L"a", -1, 2 },
        { "case-flag-negative", L"A", -1, L"a", -1, -1 },
        { "prefix", L"a", -1, L"aa", -1, FALSE },
        { "embedded-nul", L"a\0x", 3, L"a\0y", 3, FALSE },
        { "explicit-terminator", L"a", 2, L"a", -1, FALSE },
        { "mixed-counts", L"a\0a", 3, L"a", -1, FALSE },
        { "zero-count", L"x", 0, L"y", 0, FALSE },
        { "empty-terminated", L"", -1, L"", -1, FALSE },
        { "empty-source", L"", -1, L"y", 1, FALSE },
        { "empty-value", L"x", 1, L"", -1, FALSE },
        { "zero-value", L"x", -1, L"y", 0, FALSE },
        { "zero-source", L"x", 0, L"y", -1, FALSE },
        { "negative-count", L"a", -2, L"a", -1, FALSE },
        { "negative-value-count", L"a", -1, L"a", -2, FALSE },
        { "null-source", nullptr, -1, L"a", -1, FALSE },
        { "null-value", L"a", -1, nullptr, -1, FALSE },
        { "null-zero-count", nullptr, 0, L"x", 0, FALSE },
        { "both-null-zero-count", nullptr, 0, nullptr, 0, FALSE },
        { "first-and-last", L"xbAbAbY", -1, L"bA", 2, FALSE },
        { "starts-and-ends", L"abAB", -1, L"aB", -1, TRUE },
        { "overlap", L"banana", -1, L"ana", -1, FALSE },
        { "absent", L"abc", -1, L"d", -1, FALSE },
        { "supplementary-case", L"\U00010400", -1, L"\U00010428", -1, TRUE },
        { "supplementary-search", L"x\U00010400y\U00010428", -1, L"\U00010428", -1, TRUE },
        { "surrogate-prefix", L"\U00010428", 1, high, 1, TRUE },
        { "surrogate-suffix", L"\U00010428", -1, low, 1, TRUE },
        { "utf16-ordinal-order", L"\U00010000", -1, L"\ue000", -1, FALSE },
        { "sigma", L"\u03c2", -1, L"\u03c3", -1, TRUE },
        { "dotless-i", L"\u0131", -1, L"I", -1, TRUE },
        { "sharp-s", L"\u00df", -1, L"\u1e9e", -1, TRUE },
        { "kelvin-sign", L"\u212a", -1, L"K", -1, TRUE },
        { "long-s", L"\u017f", -1, L"S", -1, TRUE },
        { "no-normalization", L"\u00e9", -1, L"e\u0301", -1, TRUE },
    };
    const DWORD marker = 0x55aa;
    const DWORD searchFlags[] = {
        FIND_FROMSTART, FIND_FROMEND, FIND_STARTSWITH, FIND_ENDSWITH,
        0, FIND_FROMSTART | FIND_FROMEND, FIND_FROMSTART | NORM_IGNORECASE
    };
    for (const Input& input : cases) {
        SetLastError(marker);
        const int result = CompareStringOrdinal(input.source, input.sourceCount, input.value, input.valueCount, input.ignoreCase);
        const DWORD error = GetLastError();
        printResult("compare", input, 0, result, error);
        for (DWORD flags : searchFlags) {
            SetLastError(marker);
            const int found = FindStringOrdinal(flags, input.source, input.sourceCount, input.value, input.valueCount, input.ignoreCase);
            const DWORD findError = GetLastError();
            printResult("find", input, flags, found, findError);
        }
    }
}
