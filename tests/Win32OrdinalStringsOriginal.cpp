#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <numeric>
#include <vector>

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

static int compareUnits(unsigned left, unsigned right)
{
    const wchar_t a = static_cast<wchar_t>(left);
    const wchar_t b = static_cast<wchar_t>(right);
    const int result = CompareStringOrdinal(&a, 1, &b, 1, TRUE);
    if (result == 0) std::exit(2);
    return result;
}

static void printOrdinalKeys()
{
    const unsigned count = 65536;
    std::vector<unsigned> units(count);
    std::iota(units.begin(), units.end(), 0U);
    std::sort(units.begin(), units.end(), [](unsigned left, unsigned right) {
        const int result = compareUnits(left, right);
        return result == CSTR_LESS_THAN || (result == CSTR_EQUAL && left < right);
    });
    std::vector<unsigned> keys(count);
    unsigned rank = 0;
    for (unsigned index = 1; index < count; ++index) {
        const unsigned prev = units[index - 1];
        const unsigned next = units[index];
        const int result = compareUnits(prev, next);
        if (result == CSTR_GREATER_THAN) std::exit(3);
        const wchar_t a = static_cast<wchar_t>(prev);
        const wchar_t b = static_cast<wchar_t>(next);
        const bool equalInSearch = FindStringOrdinal(FIND_FROMSTART, &a, 1, &b, 1, TRUE) == 0;
        if (equalInSearch != (result == CSTR_EQUAL)) std::exit(4);
        if (result != CSTR_EQUAL) ++rank;
        keys[next] = rank;
    }
    for (unsigned start = 0; start < count;) {
        unsigned end = start + 1;
        while (end < count && keys[end] == keys[start] + end - start) ++end;
        std::printf("key|%u|%u|%u\n", start, end, keys[start]);
        start = end;
    }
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
    printOrdinalKeys();
}
