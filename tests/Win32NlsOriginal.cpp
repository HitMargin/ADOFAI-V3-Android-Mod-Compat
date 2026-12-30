#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <fstream>

static const UINT pages[] = {437, 850, 866, 874, 1250, 1251, 1252, 1253, 1254, 1255, 1256, 1257, 1258, 10000, 20127, 20866, 28591};
static const DWORD sentinel = 0x55aa;

static void bytes(std::ofstream& output, uint32_t value, unsigned count)
{
    for (unsigned index = 0; index < count; ++index) output.put(static_cast<char>(value >> (8 * index)));
}

static bool tables(const char* path)
{
    std::ofstream output(path, std::ios::binary);
    output.write("NLS2", 4);
    bytes(output, static_cast<uint32_t>(_countof(pages)), 4);
    for (UINT page : pages)
    {
        CPINFO info = {};
        if (!GetCPInfo(page, &info) || info.MaxCharSize != 1) return false;
        bytes(output, page, 4);
        bytes(output, info.DefaultChar[0], 1);
        for (unsigned value = 0; value < 256; ++value)
        {
            const char input = static_cast<char>(value);
            unsigned valid = 0;
            unsigned mode = 0;
            for (DWORD flags : {0u, 2u, 4u, 6u})
            {
                wchar_t decoded[8] = {};
                const int length = MultiByteToWideChar(page, flags, &input, 1, decoded, 8);
                if (length < 1 || length > 8) return false;
                bytes(output, static_cast<uint32_t>(length), 1);
                for (int index = 0; index < length; ++index) bytes(output, decoded[index], 2);
                if (MultiByteToWideChar(page, flags | MB_ERR_INVALID_CHARS, &input, 1, decoded, 8) > 0) valid |= 1u << mode;
                ++mode;
            }
            bytes(output, valid, 1);
        }
        std::vector<uint8_t> mappings;
        for (unsigned value = 0; value < 65536; ++value)
        {
            const wchar_t input = static_cast<wchar_t>(value);
            char best = 0, exact = 0;
            BOOL best_default = FALSE, exact_default = FALSE;
            if (WideCharToMultiByte(page, 0, &input, 1, &best, 1, nullptr, &best_default) != 1 ||
                WideCharToMultiByte(page, WC_NO_BEST_FIT_CHARS, &input, 1, &exact, 1, nullptr, &exact_default) != 1) return false;
            if (best == info.DefaultChar[0] && exact == info.DefaultChar[0] && best_default && exact_default) continue;
            mappings.push_back(static_cast<uint8_t>(value));
            mappings.push_back(static_cast<uint8_t>(value >> 8));
            mappings.push_back(static_cast<uint8_t>(best));
            mappings.push_back(static_cast<uint8_t>(exact));
            mappings.push_back(static_cast<uint8_t>((best_default ? 1 : 0) | (exact_default ? 2 : 0)));
        }
        bytes(output, static_cast<uint32_t>(mappings.size() / 5), 4);
        output.write(reinterpret_cast<const char*>(mappings.data()), static_cast<std::streamsize>(mappings.size()));
    }
    return output.good();
}

static void mb(const std::string& label, UINT page, DWORD flags, std::vector<uint8_t> input, int length, int capacity, bool null_input = false, bool null_output = false)
{
    input.push_back(0);
    std::vector<wchar_t> output(static_cast<size_t>(capacity > 32 ? capacity + 4 : 36), 0x5a5a);
    SetLastError(sentinel);
    const int result = MultiByteToWideChar(page, flags, null_input ? nullptr : reinterpret_cast<const char*>(input.data()), length,
        null_output ? nullptr : output.data(), capacity);
    const DWORD error = GetLastError();
    std::printf("%s|%d|%lu|", label.c_str(), result, error);
    for (wchar_t value : output) std::printf("%04X", static_cast<unsigned>(value));
    std::printf("\n");
}

static void wc(const std::string& label, UINT page, DWORD flags, std::vector<wchar_t> input, int length, int capacity,
    bool custom_default = false, bool used_pointer = true, bool null_input = false, bool null_output = false)
{
    input.push_back(0);
    std::vector<uint8_t> output(static_cast<size_t>(capacity > 32 ? capacity + 4 : 36), 0x5a);
    BOOL used = 0x12345678;
    const char replacement[] = {'!', 0};
    SetLastError(sentinel);
    const int result = WideCharToMultiByte(page, flags, null_input ? nullptr : input.data(), length,
        null_output ? nullptr : reinterpret_cast<char*>(output.data()), capacity, custom_default ? replacement : nullptr, used_pointer ? &used : nullptr);
    const DWORD error = GetLastError();
    std::printf("%s|%d|%lu|%08X|", label.c_str(), result, error, static_cast<unsigned>(used));
    for (uint8_t value : output) std::printf("%02X", static_cast<unsigned>(value));
    std::printf("\n");
}

int main(int argc, char** argv)
{
    if (argc != 2 || !tables(argv[1])) return 2;
    SetLastError(sentinel);
    const UINT acp = GetACP();
    const DWORD acp_error = GetLastError();
    std::printf("acp|%u|%lu\n", acp, acp_error);
    SetLastError(sentinel);
    const UINT oem = GetOEMCP();
    const DWORD oem_error = GetLastError();
    std::printf("oem|%u|%lu\n", oem, oem_error);
    std::vector<UINT> queries(pages, pages + _countof(pages));
    queries.insert(queries.end(), {0, 1, 2, 3, 42, 65000, 65001, 1200, 42, 99999, 0xffffffff});
    for (UINT page : queries)
    {
        SetLastError(sentinel);
        const BOOL valid = IsValidCodePage(page);
        const DWORD valid_error = GetLastError();
        std::printf("valid-%u|%d|%lu\n", page, valid, valid_error);
        CPINFO info;
        std::memset(&info, 0x5a, sizeof(info));
        SetLastError(sentinel);
        const BOOL result = GetCPInfo(page, &info);
        const DWORD error = GetLastError();
        std::printf("info-%u|%d|%lu|", page, result, error);
        const auto data = reinterpret_cast<const uint8_t*>(&info);
        for (unsigned index = 0; index < sizeof(info); ++index) std::printf("%02X", static_cast<unsigned>(data[index]));
        std::printf("\n");
    }
    unsigned index = 0;
    const std::vector<std::vector<uint8_t>> utf8 = {
        {'A', 0, 'B'}, {0xc3, 0xa9}, {0xe4, 0xb8, 0xad}, {0xf0, 0x9f, 0x98, 0x80},
        {0x80}, {0xc0, 0xaf}, {0xe0, 0x80, 0xaf}, {0xf4, 0x90, 0x80, 0x80},
        {0xf5, 0x80, 0x80, 0x80}, {0xed, 0xa0, 0x80}, {0xe2, 0x82}, {0xe2, 'A', 0x82},
        {0xef, 0xbf, 0xbd}, {0xc2, 0xc2, 0xa2}, {0xf0, 0x9f, 0x98, 'A'}
    };
    for (const auto& input : utf8)
    {
        for (DWORD flags : {0u, 8u})
        for (int capacity : {0, 1, 2, 4, 32})
            mb("utf8-mb-" + std::to_string(index++), CP_UTF8, flags, input, static_cast<int>(input.size()), capacity);
    }
    for (DWORD flags : {1u, 2u, 3u, 4u, 16u, 0xffffffffu}) mb("utf8-mb-flags-" + std::to_string(flags), CP_UTF8, flags, {'A'}, 1, 4);
    for (int length : {-2, -1, 0, 1, 3})
    for (int capacity : {-1, 0, 1, 4}) mb("mb-length-" + std::to_string(length) + "-" + std::to_string(capacity), CP_UTF8, 0, {'A', 0, 'B'}, length, capacity);
    index = 0;
    const std::vector<std::vector<wchar_t>> wide = {
        {L'A', 0, L'B'}, {0xe9, 0x4e2d, 0x20ac}, {0xd83d, 0xde00}, {0xd800}, {0xdc00},
        {0xd800, L'A', 0xdc00}, {0xd800, 0xd800, 0xdc00}, {0xfffd}, {0xffff}, {0xfdd0}
    };
    for (const auto& input : wide)
    for (DWORD flags : {0u, 128u})
    for (int capacity : {0, 1, 2, 4, 32})
        wc("utf8-wc-" + std::to_string(index++), CP_UTF8, flags, input, static_cast<int>(input.size()), capacity, false, false);
    for (DWORD flags : {1u, 2u, 16u, 32u, 64u, 512u, 1024u, 0xffffffffu})
        wc("utf8-wc-flags-" + std::to_string(flags), CP_UTF8, flags, {L'A'}, 1, 4, false, false);
    for (int length : {-2, -1, 0, 1, 3})
    for (int capacity : {-1, 0, 1, 4}) wc("wc-length-" + std::to_string(length) + "-" + std::to_string(capacity), CP_UTF8, 0, {L'A', 0, L'B'}, length, capacity, false, false);
    for (UINT page : pages)
    {
        const std::string prefix = "sb-" + std::to_string(page) + "-";
        const std::vector<uint8_t> input = {'A', 0x80, 0x81, 0x8d, 0x90, 0x9d, 0xa0, 0xc0, 0xe9, 0xff, 0, 'Z'};
        for (DWORD flags : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 0xffffffffu})
        for (int capacity : {0, 1, 8, 32})
            mb(prefix + "mb-" + std::to_string(flags) + "-" + std::to_string(capacity), page, flags, input, static_cast<int>(input.size()), capacity);
        const std::vector<wchar_t> text = {L'A', 0x00e9, 0x20ac, 0x4e2d, 0xff21, 0x2212, 0xd83d, 0xde00, 0xd800, 0, L'Z'};
        for (DWORD flags : {0u, 16u, 32u, 64u, 128u, 512u, 528u, 544u, 576u, 1024u, 1536u, 0xffffffffu})
        for (int capacity : {0, 1, 8, 32})
        for (bool custom : {false, true})
            wc(prefix + "wc-" + std::to_string(flags) + "-" + std::to_string(capacity) + "-" + std::to_string(custom), page, flags, text, static_cast<int>(text.size()), capacity, custom);
        index = 0;
        for (const auto& combining : std::vector<std::vector<wchar_t>>{{L'e', 0x0301}, {L'a', 0x0301, 0x0308}, {L'x', 0x0301}, {0x0301, L'e'}, {L'A', 0x030a, 0x0301}})
        {
            for (DWORD flags : {0u, 512u, 528u, 544u, 576u, 1024u, 1536u})
                wc(prefix + "combine-" + std::to_string(index) + "-" + std::to_string(flags), page, flags, combining, static_cast<int>(combining.size()), 32, true);
            ++index;
        }
        std::vector<uint8_t> all;
        for (unsigned value = 0; value < 256; ++value) all.push_back(static_cast<uint8_t>(value));
        mb(prefix + "all", page, 0, all, 256, 260);
        mb(prefix + "all-composite", page, MB_COMPOSITE, all, 256, 1024);
        mb(prefix + "all-glyph", page, MB_USEGLYPHCHARS, all, 256, 1024);
        mb(prefix + "all-composite-glyph", page, MB_COMPOSITE | MB_USEGLYPHCHARS, all, 256, 1024);
    }
    std::vector<uint8_t> symbol_bytes(256);
    for (unsigned value = 0; value < 256; ++value) symbol_bytes[value] = static_cast<uint8_t>(value);
    mb("symbol-all", CP_SYMBOL, 0, symbol_bytes, 256, 260);
    for (DWORD flags : {0u, 1u, 2u, 8u})
    {
        mb("symbol-flags-" + std::to_string(flags), CP_SYMBOL, flags, {0x1f, 0x20, 0x7f, 0x80, 0xff}, 5, 8);
        wc("symbol-wc-" + std::to_string(flags), CP_SYMBOL, flags, {0x1f, 0x20, 0xf020, 0xf07f, 0xf0ff}, 5, 8, false, false);
    }
    for (bool custom : {false, true})
    for (bool used : {false, true}) wc("symbol-default-" + std::to_string(custom) + "-" + std::to_string(used), CP_SYMBOL, 0, {0xf041}, 1, 8, custom, used);
    index = 0;
    for (UINT page : {0u, 1u, 2u, 3u, 42u, 1200u, 99999u, 0xffffffffu})
    {
        mb("alias-mb-" + std::to_string(index), page, 0, {0xc3, 0xa9, 0}, 2, 8);
        wc("alias-wc-" + std::to_string(index++), page, 0, {0xe9}, 1, 8, false, false);
    }
    index = 0;
    for (UINT page : {65001u, 1252u})
    for (bool null_input : {false, true})
    for (bool null_output : {false, true})
    for (int capacity : {0, 4})
    {
        mb("null-mb-" + std::to_string(index), page, 0, {'A'}, 1, capacity, null_input, null_output);
        wc("null-wc-" + std::to_string(index++), page, 0, {L'A'}, 1, capacity, false, false, null_input, null_output);
    }
    for (bool custom : {false, true})
    for (bool used : {false, true})
        wc("utf8-default-" + std::to_string(custom) + "-" + std::to_string(used), CP_UTF8, 0, {L'A'}, 1, 8, custom, used);
    return 0;
}
