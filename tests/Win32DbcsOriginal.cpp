#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <fstream>

static const UINT pages[] = {932, 936, 949, 950, 1361};
static const DWORD sentinel = 0x55aa;

static void bytes(std::ofstream& output, uint32_t value, unsigned count)
{
    for (unsigned index = 0; index < count; ++index) output.put(static_cast<char>(value >> (8 * index)));
}

static std::vector<wchar_t> decode(UINT page, DWORD flags, const std::vector<uint8_t>& input)
{
    wchar_t output[16] = {};
    const int length = MultiByteToWideChar(page, flags, reinterpret_cast<const char*>(input.data()),
        static_cast<int>(input.size()), output, static_cast<int>(_countof(output)));
    return length > 0 ? std::vector<wchar_t>(output, output + length) : std::vector<wchar_t>();
}

static void write_text(std::ofstream& output, const std::vector<wchar_t>& text)
{
    bytes(output, static_cast<uint32_t>(text.size()), 1);
    for (wchar_t character : text) bytes(output, character, 2);
}

static unsigned consumed(UINT page, uint8_t lead, uint8_t trail)
{
    const auto pair = decode(page, 0, {lead, trail});
    const auto prefix = decode(page, 0, {lead});
    for (unsigned value : {0x30u, 0x31u, 0x40u, 0x41u, 0x80u, 0xa1u})
    {
        const uint8_t next = static_cast<uint8_t>(value);
        const auto actual = decode(page, 0, {lead, trail, next});
        auto consume_one = prefix;
        const auto remaining = decode(page, 0, {trail, next});
        consume_one.insert(consume_one.end(), remaining.begin(), remaining.end());
        auto consume_two = pair;
        const auto last = decode(page, 0, {next});
        consume_two.insert(consume_two.end(), last.begin(), last.end());
        if (consume_one != consume_two)
        {
            if (actual == consume_one) return 1;
            if (actual == consume_two) return 2;
            return 0;
        }
    }
    return 2;
}

static bool tables(const char* path)
{
    std::ofstream output(path, std::ios::binary);
    output.write("NLD1", 4);
    bytes(output, static_cast<uint32_t>(_countof(pages)), 4);
    for (UINT page : pages)
    {
        CPINFO info = {};
        if (!GetCPInfo(page, &info) || info.MaxCharSize != 2) return false;
        bytes(output, page, 4);
        output.write(reinterpret_cast<const char*>(&info), 18);
        for (unsigned value = 0; value < 256; ++value)
        {
            unsigned valid = 0, mode = 0;
            for (DWORD flags : {0u, 2u, 4u, 6u})
            {
                const auto text = decode(page, flags, {static_cast<uint8_t>(value)});
                if (text.empty() || text.size() > 8) return false;
                write_text(output, text);
                if (!decode(page, flags | MB_ERR_INVALID_CHARS, {static_cast<uint8_t>(value)}).empty()) valid |= 1u << mode;
                ++mode;
            }
            bytes(output, valid, 1);
        }
        unsigned pair_count = 0;
        for (unsigned lead = 0; lead < 256; ++lead)
            if (IsDBCSLeadByteEx(page, static_cast<BYTE>(lead))) pair_count += 256;
        bytes(output, pair_count, 4);
        for (unsigned lead = 0; lead < 256; ++lead)
        {
            if (!IsDBCSLeadByteEx(page, static_cast<BYTE>(lead))) continue;
            for (unsigned trail = 0; trail < 256; ++trail)
            {
                bytes(output, (lead << 8) | trail, 2);
                const unsigned count = consumed(page, static_cast<uint8_t>(lead), static_cast<uint8_t>(trail));
                if (count == 0) return false;
                bytes(output, count, 1);
                unsigned valid = 0, mode = 0;
                for (DWORD flags : {0u, 2u, 4u, 6u})
                {
                    const std::vector<uint8_t> input = {static_cast<uint8_t>(lead), static_cast<uint8_t>(trail)};
                    const auto text = decode(page, flags, input);
                    if (text.empty() || text.size() > 8) return false;
                    write_text(output, text);
                    if (!decode(page, flags | MB_ERR_INVALID_CHARS, input).empty()) valid |= 1u << mode;
                    ++mode;
                }
                bytes(output, valid, 1);
            }
        }
        std::vector<uint8_t> mappings;
        for (unsigned value = 0; value < 65536; ++value)
        {
            const wchar_t input = static_cast<wchar_t>(value);
            char best[2] = {}, exact[2] = {};
            BOOL best_default = FALSE, exact_default = FALSE;
            const int best_length = WideCharToMultiByte(page, 0, &input, 1, best, 2, nullptr, &best_default);
            const int exact_length = WideCharToMultiByte(page, WC_NO_BEST_FIT_CHARS, &input, 1, exact, 2, nullptr, &exact_default);
            if (best_length < 1 || exact_length < 1) return false;
            if (best_default && exact_default) continue;
            mappings.push_back(static_cast<uint8_t>(value));
            mappings.push_back(static_cast<uint8_t>(value >> 8));
            mappings.push_back(static_cast<uint8_t>(best[0]));
            mappings.push_back(static_cast<uint8_t>(best[1]));
            mappings.push_back(static_cast<uint8_t>(exact[0]));
            mappings.push_back(static_cast<uint8_t>(exact[1]));
            mappings.push_back(static_cast<uint8_t>(best_length));
            mappings.push_back(static_cast<uint8_t>(exact_length));
            mappings.push_back(static_cast<uint8_t>((best_default ? 1 : 0) | (exact_default ? 2 : 0)));
        }
        bytes(output, static_cast<uint32_t>(mappings.size() / 9), 4);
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
    bool custom_default = false, bool used_pointer = true, bool null_input = false, bool null_output = false, unsigned replacement_value = 0x21)
{
    input.push_back(0);
    std::vector<uint8_t> output(static_cast<size_t>(capacity > 32 ? capacity + 4 : 36), 0x5a);
    BOOL used = 0x12345678;
    const char replacement[] = {static_cast<char>(replacement_value), static_cast<char>(replacement_value >> 8), 0};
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
    for (UINT page : pages)
    {
        const std::string prefix = "db-" + std::to_string(page) + "-";
        CPINFO info;
        std::memset(&info, 0x5a, sizeof(info));
        SetLastError(sentinel);
        const BOOL result = GetCPInfo(page, &info);
        const DWORD error = GetLastError();
        std::printf("%sinfo|%d|%lu|", prefix.c_str(), result, error);
        const auto data = reinterpret_cast<const uint8_t*>(&info);
        for (unsigned offset = 0; offset < sizeof(info); ++offset) std::printf("%02X", static_cast<unsigned>(data[offset]));
        std::printf("\n");
        SetLastError(sentinel);
        const BOOL valid = IsValidCodePage(page);
        const DWORD valid_error = GetLastError();
        std::printf("%svalid|%d|%lu\n", prefix.c_str(), valid, valid_error);
        unsigned index = 0;
        const std::vector<std::vector<uint8_t>> inputs = {
            {0x41, 0, 0x42}, {0x81}, {0x81, 0x30}, {0x81, 0x40}, {0x81, 0x81, 0x40},
            {0x82, 0xa0, 0x41}, {0xd6, 0xd0}, {0xa4, 0xa4}, {0xc7, 0xd1},
            {0xff, 0xfe, 0x41}, {0x81, 0, 0x41}, {0x81, 0x7f, 0x81, 0xff}
        };
        for (const auto& input : inputs)
        {
            for (DWORD flags : {0u, 2u, 8u, 10u})
            for (int capacity : {0, 1, 2, 8, 32})
                mb(prefix + "mb-" + std::to_string(index) + "-" + std::to_string(flags) + "-" + std::to_string(capacity),
                    page, flags, input, static_cast<int>(input.size()), capacity);
            ++index;
        }
        index = 0;
        const std::vector<std::vector<wchar_t>> texts = {
            {L'A', 0, L'B'}, {0x4e2d, 0x6587}, {0x65e5, 0x672c, 0x3042}, {0xd55c, 0xad6d},
            {0x00e9, 0x20ac, 0xff21, 0x2212}, {0xd83d, 0xde00, 0xd800, L'A', 0xdc00},
            {L'e', 0x0301}, {L'x', 0x0301}, {L'A', 0x030a, 0x0301}
        };
        for (const auto& text : texts)
        {
            for (DWORD flags : {0u, 128u, 512u, 528u, 544u, 576u, 1024u, 1536u})
            for (int capacity : {0, 1, 2, 8, 32})
            for (bool custom : {false, true})
                wc(prefix + "wc-" + std::to_string(index) + "-" + std::to_string(flags) + "-" + std::to_string(capacity) + "-" + std::to_string(custom),
                    page, flags, text, static_cast<int>(text.size()), capacity, custom);
            ++index;
        }
        index = 0;
        for (unsigned replacement : {0x4081u, 0x3081u, 0x0081u, 0xffffu})
        for (int capacity : {0, 1, 2, 3, 8})
            wc(prefix + "replacement-" + std::to_string(index++), page, 0, {0xd800, L'A'}, 2, capacity,
                true, true, false, false, replacement);
        for (unsigned lead = 0; lead < 256; ++lead)
        {
            if (!IsDBCSLeadByteEx(page, static_cast<BYTE>(lead))) continue;
            std::vector<uint8_t> input;
            for (unsigned trail = 0; trail < 256; ++trail)
            {
                input.push_back(static_cast<uint8_t>(lead));
                input.push_back(static_cast<uint8_t>(trail));
            }
            for (DWORD flags : {0u, 2u, 4u, 6u})
                mb(prefix + "pairs-" + std::to_string(lead) + "-" + std::to_string(flags), page, flags, input,
                    static_cast<int>(input.size()), 2048);
        }
        index = 0;
        const std::vector<std::vector<uint8_t>> boundaries = {
            {0x41, 0x81}, {0x41, 0x81, 0}, {0x41, 0x81, 0x30, 0x42},
            {0x41, 0xff, 0x42}, {0x41, 0xfe, 0x42}, {0x41, 0xd6, 0xd0, 0x81},
            {0x41, 0x82, 0xa0, 0x42}, {0x41, 0x81, 0x7f, 0x42}
        };
        for (const auto& input : boundaries)
        {
            for (DWORD flags : {0u, 2u, 4u, 6u, 8u, 10u, 12u, 14u})
            for (int capacity : {0, 1, 2, 3, 8})
                mb(prefix + "boundary-" + std::to_string(index) + "-" + std::to_string(flags) + "-" + std::to_string(capacity),
                    page, flags, input, static_cast<int>(input.size()), capacity);
            ++index;
        }
        index = 0;
        const std::vector<std::vector<wchar_t>> replacements = {
            {0xd800}, {0xd800, 0xd800}, {L'A', 0xd800, L'B'}, {0xd800, 0x4e2d, 0xd800}, {0x00e9, L'A'},
            {0x4e2d, L'A'}, {0x0378, 0x0378}, {0xfffd, 0xfffd}
        };
        for (const auto& text : replacements)
        {
            for (unsigned replacement : {0x4081u, 0x3081u, 0x0081u, 0xffffu, 0xa1a1u})
            for (DWORD flags : {0u, 1024u})
            for (int capacity : {0, 1, 2, 3, 4, 8})
                wc(prefix + "custom-" + std::to_string(index) + "-" + std::to_string(replacement) + "-" +
                    std::to_string(flags) + "-" + std::to_string(capacity), page, flags, text, static_cast<int>(text.size()), capacity,
                    true, true, false, false, replacement);
            ++index;
        }
        std::vector<wchar_t> bmp;
        for (unsigned value = 0; value < 65536; ++value) bmp.push_back(static_cast<wchar_t>(value));
        for (DWORD flags : {0u, 1024u})
            wc(prefix + "bmp-" + std::to_string(flags), page, flags, bmp, static_cast<int>(bmp.size()), 131072);
    }
    return 0;
}
