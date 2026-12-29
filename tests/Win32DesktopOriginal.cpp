#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <initializer_list>

// An in-memory bitmap makes the comparison independent of the runner's display.
static void bitmap(bool topDown)
{
    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    auto& header = info.bmiHeader;
    header.biSize = sizeof(header);
    header.biWidth = 3;
    header.biHeight = topDown ? -2 : 2;
    header.biPlanes = 1;
    header.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    const char* direction = topDown ? "top" : "bottom";
    if (!dc || !dib || !bits) {
        std::printf("bitmap-error|%lu\n", GetLastError());
        return;
    }
    for (int i = 0; i < 6; ++i) static_cast<DWORD*>(bits)[i] = 0xa0102030UL + i * 0x01010101UL;
    for (int bytes : {0, 1, 31, 32, 33, 64, 103, 104}) {
        DIBSECTION section{};
        int result = GetObjectW(dib, bytes, &section);
        const BITMAP& bm = section.dsBm;
        std::printf("%s-object-%d|%d|%ld|%ld|%ld|%u|%u|%d|%ld|%lu\n", direction, bytes, result,
            bm.bmWidth, bm.bmHeight, bm.bmWidthBytes, bm.bmPlanes, bm.bmBitsPixel,
            bm.bmBits == bits, section.dsBmih.biHeight, section.dsBmih.biSizeImage);
    }
    std::printf("%s-size|%d|%d|%lu|%lu\n", direction, GetObjectA(dib, 0, nullptr),
        GetObjectW(dib, sizeof(DIBSECTION), nullptr), GetObjectType(dc), GetObjectType(dib));
    BITMAPINFO query{};
    query.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    int rows = GetDIBits(dc, dib, 0, 0, nullptr, &query, DIB_RGB_COLORS);
    const auto& q = query.bmiHeader;
    std::printf("%s-query|%d|%ld|%ld|%u|%u|%lu|%lu\n", direction, rows, q.biWidth, q.biHeight,
        q.biPlanes, q.biBitCount, q.biCompression, q.biSizeImage);
    for (int height : {-2, 2}) {
        for (int bpp : {24, 32}) {
            for (UINT start : {0U, 1U, 2U}) {
                for (UINT count : {0U, 1U, 2U, 3U}) {
                    BITMAPINFO dst = info;
                    dst.bmiHeader.biHeight = height;
                    dst.bmiHeader.biBitCount = static_cast<WORD>(bpp);
                    DWORD pixels[9];
                    std::memset(pixels, 0x55, sizeof(pixels));
                    rows = GetDIBits(dc, dib, start, count, pixels, &dst, DIB_RGB_COLORS);
                    std::printf("%s-get-%d-%d-%u-%u|%d|%ld|%lu", direction, height, bpp, start, count,
                        rows, dst.bmiHeader.biHeight, dst.bmiHeader.biSizeImage);
                    for (int j = 0; j < 6; ++j) std::printf("|%08lX", pixels[j]);
                    std::printf("\n");
                }
            }
        }
    }
    HGDIOBJ original = SelectObject(dc, dib);
    HDC other = CreateCompatibleDC(nullptr);
    HGDIOBJ duplicate = SelectObject(other, dib);
    std::printf("%s-select|%d|%d|%d|%d|%08lX|%08lX|%08lX\n", direction, original != nullptr,
        GetCurrentObject(dc, OBJ_BITMAP) == dib, SelectObject(dc, dib) == dib, duplicate != nullptr,
        GetPixel(dc, 0, 0), GetPixel(dc, 2, 1), GetPixel(dc, 3, 1));
    DWORD top = GetPixel(dc, 0, 0);
    DWORD write = SetPixel(dc, 1, 1, RGB(171, 205, 239));
    GdiFlush();
    std::printf("%s-set|%08lX|%08lX|%08lX|%08lX|%08lX\n", direction, top, write,
        GetPixel(dc, 1, 1), static_cast<DWORD*>(bits)[1], static_cast<DWORD*>(bits)[4]);
    BOOL deferred = DeleteObject(dib);
    DWORD heldType = GetObjectType(dib);
    bool restored = SelectObject(dc, original) == dib;
    DWORD afterType = GetObjectType(dib);
    BOOL released = DeleteObject(dib);
    std::printf("%s-delete|%d|%lu|%d|%lu|%d\n", direction, deferred, heldType, restored, afterType, released);
    DeleteDC(other);
    DeleteDC(dc);
}

int main()
{
    std::printf("layouts|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu\n", sizeof(INPUT), sizeof(KEYBDINPUT),
        sizeof(MOUSEINPUT), sizeof(CURSORINFO), sizeof(ICONINFO), sizeof(BITMAP), sizeof(BITMAPINFOHEADER), sizeof(DIBSECTION));
    for (int size : {0, 16, 23, 25}) {
        CURSORINFO info{};
        info.cbSize = static_cast<DWORD>(size);
        SetLastError(1234);
        BOOL ok = GetCursorInfo(&info);
        std::printf("cursor-size-%d|%d|%lu\n", size, ok, GetLastError());
    }
    INPUT input{};
    for (int size : {0, 1, 28, 39, 41}) {
        SetLastError(1234);
        UINT count = SendInput(1, &input, size);
        std::printf("send-size-%d|%u|%lu\n", size, count, GetLastError());
    }
    SetLastError(1234);
    UINT count = SendInput(0, &input, sizeof(input));
    std::printf("send-empty|%u|%lu\n", count, GetLastError());
    HKL us = LoadKeyboardLayoutW(L"00000409", 0);
    if (!us) return 2;
    for (UINT type = 0; type < 5; ++type) {
        for (UINT prefix : {0U, 0xe000U, 0xe100U}) {
            if (prefix && type != MAPVK_VSC_TO_VK && type != MAPVK_VSC_TO_VK_EX) continue;
            std::printf("map-%u-%04X", type, prefix);
            for (UINT value = 0; value < 256; ++value)
                std::printf("|%08X", MapVirtualKeyExW(prefix | value, type, us));
            std::printf("\n");
        }
    }
    std::printf("vk-scan");
    for (WCHAR c = 0; c < 256; ++c) std::printf("|%04X", static_cast<WORD>(VkKeyScanExW(c, us)));
    std::printf("\n");
    bitmap(false);
    bitmap(true);
    return 0;
}
