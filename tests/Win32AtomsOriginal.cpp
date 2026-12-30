#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <string>

static std::wstring processId;

static std::wstring Normalize(std::wstring value)
{
    size_t position = value.find(processId);
    if (position != std::wstring::npos) value.replace(position, processId.size(), L"00000000");
    return value;
}

static void Text(const std::wstring& text)
{
    for (wchar_t value : Normalize(text)) std::printf("%04x", static_cast<unsigned>(value));
}

static void Text(const std::string& text)
{
    std::wstring wide;
    int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (size > 0) {
        wide.resize(static_cast<size_t>(size));
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), &wide[0], size);
    }
    Text(wide);
}

static std::string Ansi(const std::wstring& text)
{
    int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<size_t>(size), '\0');
    if (size > 0) WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), &result[0], size, nullptr, nullptr);
    return result;
}

template <typename Call>
static ATOM Atom(const std::string& label, Call call)
{
    SetLastError(0x55aa);
    ATOM value = call();
    DWORD error = GetLastError();
    unsigned normalized = value >= 0xc000u ? 0xc000u : static_cast<unsigned>(value);
    std::printf("%s|%u|%lu\n", label.c_str(), normalized, error);
    return value;
}

template <typename Call>
static void Number(const std::string& label, Call call)
{
    SetLastError(0x55aa);
    unsigned long value = static_cast<unsigned long>(call());
    DWORD error = GetLastError();
    std::printf("%s|%lu|%lu\n", label.c_str(), value, error);
}

static void Name(const std::string& label, bool global, bool wide, ATOM atom, int capacity)
{
    wchar_t wideBuffer[512];
    char ansiBuffer[512];
    std::fill_n(wideBuffer, 512, static_cast<wchar_t>(0x4b4b));
    std::fill_n(ansiBuffer, 512, static_cast<char>(0x4b));
    SetLastError(0x55aa);
    UINT count;
    if (wide) count = global ? GlobalGetAtomNameW(atom, wideBuffer, capacity) : GetAtomNameW(atom, wideBuffer, capacity);
    else count = global ? GlobalGetAtomNameA(atom, ansiBuffer, capacity) : GetAtomNameA(atom, ansiBuffer, capacity);
    DWORD error = GetLastError();
    unsigned length = std::min(static_cast<unsigned>(count), 511u);
    std::printf("%s|%u|%lu|", label.c_str(), count, error);
    if (wide) Text(std::wstring(wideBuffer, length));
    else Text(std::string(ansiBuffer, length));
    std::printf("|");
    for (unsigned i = 0; i < 4; ++i) {
        unsigned unit = wide ? static_cast<unsigned>(wideBuffer[i]) : static_cast<unsigned char>(ansiBuffer[i]);
        std::printf("%04x", unit);
    }
    unsigned guard = capacity >= 0 && capacity < 512 ? static_cast<unsigned>(capacity) : 511u;
    unsigned unit = wide ? static_cast<unsigned>(wideBuffer[guard]) : static_cast<unsigned char>(ansiBuffer[guard]);
    std::printf("|%04x\n", unit);
}

static void Table(bool global, const std::wstring& prefix)
{
    auto addW = global ? GlobalAddAtomW : AddAtomW;
    auto addA = global ? GlobalAddAtomA : AddAtomA;
    auto findW = global ? GlobalFindAtomW : FindAtomW;
    auto findA = global ? GlobalFindAtomA : FindAtomA;
    auto remove = global ? GlobalDeleteAtom : DeleteAtom;
    std::string tag = global ? "global-" : "local-";
    std::wstring text = prefix + L"_Mixed";
    std::wstring upper = text;
    for (wchar_t& value : upper) if (value >= L'a' && value <= L'z') value = static_cast<wchar_t>(value - (L'a' - L'A'));
    std::string ansi = Ansi(text);
    Atom(tag + "initial-find", [&] { return findW(text.c_str()); });
    ATOM first = Atom(tag + "add-wide", [&] { return addW(text.c_str()); });
    ATOM second = Atom(tag + "add-case", [&] { return addW(upper.c_str()); });
    ATOM third = Atom(tag + "add-ansi", [&] { return addA(ansi.c_str()); });
    std::printf("%sidentity|%d|%d|%d|%d\n", tag.c_str(), first == second, first == third,
        findW(upper.c_str()) == first, findA(ansi.c_str()) == first);
    for (int capacity : { -1, 0, 1, 2, 5, 256 }) {
        Name(tag + "name-wide-" + std::to_string(capacity), global, true, first, capacity);
        Name(tag + "name-ansi-" + std::to_string(capacity), global, false, first, capacity);
    }
    Atom(tag + "delete-case", [&] { return remove(second); });
    Atom(tag + "find-two-refs", [&] { return findW(text.c_str()); });
    Atom(tag + "delete-ansi", [&] { return remove(third); });
    Atom(tag + "find-one-ref", [&] { return findW(text.c_str()); });
    Atom(tag + "delete-final", [&] { return remove(first); });
    Atom(tag + "find-deleted", [&] { return findW(text.c_str()); });
    if (!global) Name(tag + "name-deleted", false, true, first, 256);
    for (unsigned value : { 0u, 1u, 42u, 49151u }) {
        std::string label = tag + "integer-" + std::to_string(value);
        ATOM atom = Atom(label + "-add-wide", [&] { return addW(reinterpret_cast<LPCWSTR>(static_cast<ULONG_PTR>(value))); });
        Atom(label + "-find-ansi", [&] { return findA(reinterpret_cast<LPCSTR>(static_cast<ULONG_PTR>(value))); });
        Name(label + "-name-wide", global, true, atom, 256);
        Name(label + "-name-ansi-short", global, false, atom, 2);
        Atom(label + "-delete", [&] { return remove(atom); });
    }
    for (const wchar_t* value : { L"", L"#0", L"#1", L"#00042", L"#49151", L"#49152", L"#65535", L"#65536", L"#+1", L"#-1", L"#1x" }) {
        std::wstring key(value);
        std::string suffix = Ansi(key);
        std::string label = tag + "numeric-string-" + (suffix.empty() ? "empty" : suffix);
        ATOM atom = Atom(label + "-add", [&] { return addW(value); });
        Atom(label + "-find", [&] { return findW(value); });
        Name(label + "-name", global, true, atom, 256);
        if (atom) Atom(label + "-delete", [&] { return remove(atom); });
    }
    for (unsigned size : { 255u, 256u }) {
        std::wstring key = prefix + std::wstring(size - prefix.size(), L'x');
        std::string label = tag + "length-" + std::to_string(size);
        ATOM atom = Atom(label + "-add", [&] { return addW(key.c_str()); });
        Atom(label + "-find", [&] { return findW(key.c_str()); });
        Name(label + "-name", global, true, atom, 256);
        if (atom) Atom(label + "-delete", [&] { return remove(atom); });
    }
    std::wstring unicode = prefix + L"_\u03a9\u4e2d";
    ATOM unicodeAtom = Atom(tag + "unicode-add", [&] { return addW(unicode.c_str()); });
    Name(tag + "unicode-name-wide", global, true, unicodeAtom, 256);
    Name(tag + "unicode-name-ansi", global, false, unicodeAtom, 256);
    Name(tag + "unicode-name-ansi-short", global, false, unicodeAtom, static_cast<int>(prefix.size() + 3));
    Atom(tag + "unicode-delete", [&] { return remove(unicodeAtom); });
}

static void Integration(const std::wstring& prefix)
{
    std::wstring message = prefix + L"_registered_message";
    std::string ansi = Ansi(message);
    Atom("cross-message-global-before", [&] { return GlobalFindAtomW(message.c_str()); });
    ATOM registered = Atom("cross-message-register-wide", [&] { return static_cast<ATOM>(RegisterWindowMessageW(message.c_str())); });
    ATOM other = Atom("cross-message-register-ansi", [&] { return static_cast<ATOM>(RegisterWindowMessageA(ansi.c_str())); });
    ATOM found = Atom("cross-message-global-after", [&] { return GlobalFindAtomW(message.c_str()); });
    ATOM added = Atom("cross-message-global-add", [&] { return GlobalAddAtomW(message.c_str()); });
    std::printf("cross-message-identity|%d|%d|%d\n", registered == other, registered == found, registered == added);
    for (unsigned index = 0; index < 4; ++index)
        Atom("cross-message-delete-" + std::to_string(index), [&] { return GlobalDeleteAtom(added); });
    Atom("cross-message-find-after-delete", [&] { return GlobalFindAtomW(message.c_str()); });
    std::wstring className = prefix + L"_registered_class";
    WNDCLASSW definition = {};
    definition.lpfnWndProc = DefWindowProcW;
    definition.hInstance = GetModuleHandleW(nullptr);
    definition.lpszClassName = className.c_str();
    Atom("cross-class-global-before", [&] { return GlobalFindAtomW(className.c_str()); });
    ATOM classAtom = Atom("cross-class-register", [&] { return RegisterClassW(&definition); });
    found = Atom("cross-class-global-after", [&] { return GlobalFindAtomW(className.c_str()); });
    added = Atom("cross-class-global-add", [&] { return GlobalAddAtomW(className.c_str()); });
    std::printf("cross-class-identity|%d|%d\n", classAtom == found, classAtom == added);
    Number("cross-class-unregister", [&] { return UnregisterClassW(className.c_str(), definition.hInstance); });
    Atom("cross-class-find-after-unregister", [&] { return GlobalFindAtomW(className.c_str()); });
    Atom("cross-class-delete", [&] { return GlobalDeleteAtom(added); });
    Atom("cross-class-find-after-delete", [&] { return GlobalFindAtomW(className.c_str()); });
}

int main()
{
    wchar_t id[16];
    swprintf_s(id, L"%08lu", GetCurrentProcessId());
    processId = id;
    if (GetACP() != CP_UTF8) return 7;
    std::wstring prefix = L"ADOFAI_WIN32_ATOM_" + processId;
    for (DWORD size : { 0u, 1u, 37u, 4096u })
        Number("init-" + std::to_string(size), [&] { return InitAtomTable(size); });
    MSG ignored = {};
    PeekMessageW(&ignored, nullptr, 0, 0, PM_NOREMOVE);
    Table(false, prefix);
    Table(true, prefix);
    for (DWORD flags : { 0u, 1u, 2u, 3u, 4u, 0xffffffffu }) {
        std::wstring key = prefix + L"_flags_" + std::to_wstring(flags);
        std::string ansi = Ansi(key);
        std::string tag = "global-ex-" + std::to_string(flags);
        ATOM atom = Atom(tag + "-add-wide", [&] { return GlobalAddAtomExW(key.c_str(), flags); });
        ATOM other = Atom(tag + "-add-ansi", [&] { return GlobalAddAtomExA(ansi.c_str(), flags); });
        Atom(tag + "-find", [&] { return GlobalFindAtomW(key.c_str()); });
        if (atom) Atom(tag + "-delete-wide", [&] { return GlobalDeleteAtom(atom); });
        if (other) Atom(tag + "-delete-ansi", [&] { return GlobalDeleteAtom(other); });
        Atom(tag + "-find-after-delete", [&] { return GlobalFindAtomW(key.c_str()); });
    }
    Integration(prefix);
    return 0;
}
