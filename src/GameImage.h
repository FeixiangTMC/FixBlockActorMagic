#pragma once

#include "Client.h"

#include <Windows.h>
#include <winver.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace magic {
using Byte = std::uint8_t;
using Rva = std::uint32_t;

// 只限定已验证的发行版本，不依赖映像大小、时间戳或链接地址。
inline bool supportedClient(wchar_t const* path) {
    DWORD unused{};
    auto size = GetFileVersionInfoSizeW(path, &unused);
    if (!size) return false;
    std::vector<Byte> data(size);
    if (!GetFileVersionInfoW(path, 0, size, data.data())) return false;
    void* value{};
    UINT length{};
    if (!VerQueryValueW(data.data(), L"\\", &value, &length) || length < sizeof(VS_FIXEDFILEINFO)) return false;
    auto const& v = *static_cast<VS_FIXEDFILEINFO const*>(value);
    constexpr auto supported = client::version;
    return v.dwSignature == VS_FFI_SIGNATURE && HIWORD(v.dwFileVersionMS) == supported[0] &&
           LOWORD(v.dwFileVersionMS) == supported[1] && HIWORD(v.dwFileVersionLS) == supported[2] &&
           LOWORD(v.dwFileVersionLS) == supported[3];
}

struct Range {
    Rva begin{}, end{};

    bool contains(Rva at, std::size_t length = 1) const { return at >= begin && at < end && length <= end - at; }
    explicit operator bool() const { return begin < end; }
};

// Use a read-only PE view, never running the game or changing its file.
class GameImage {
    std::span<RUNTIME_FUNCTION const> functions;

  public:
    Byte const* data{};
    Range text{};

    explicit GameImage(wchar_t const* path) {
        auto file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0,
                                nullptr);
        if (file == INVALID_HANDLE_VALUE) return;
        auto map = CreateFileMappingW(file, nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, nullptr);
        CloseHandle(file);
        if (!map) return;
        data = static_cast<Byte const*>(MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0));
        CloseHandle(map);
        if (!data) return;
        auto dos = reinterpret_cast<IMAGE_DOS_HEADER const*>(data);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) return;
        auto pe = reinterpret_cast<IMAGE_NT_HEADERS64 const*>(data + dos->e_lfanew);
        auto const& opt = pe->OptionalHeader;
        if (pe->Signature != IMAGE_NT_SIGNATURE || pe->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
            opt.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            opt.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXCEPTION ||
            pe->FileHeader.SizeOfOptionalHeader != sizeof(opt) ||
            dos->e_lfanew + sizeof(*pe) + pe->FileHeader.NumberOfSections * sizeof(IMAGE_SECTION_HEADER) >
                opt.SizeOfHeaders)
            return;
        auto const& table = opt.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
        Range image{0, opt.SizeOfImage};
        if (!table.Size || table.Size % sizeof(RUNTIME_FUNCTION) ||
            !image.contains(table.VirtualAddress, table.Size))
            return;
        functions = {reinterpret_cast<RUNTIME_FUNCTION const*>(data + table.VirtualAddress),
                     table.Size / sizeof(RUNTIME_FUNCTION)};
        auto s = IMAGE_FIRST_SECTION(pe);
        for (unsigned i = 0; i < pe->FileHeader.NumberOfSections; ++i, ++s) {
            if (!std::memcmp(s->Name, ".text", 6) && (s->Characteristics & IMAGE_SCN_MEM_EXECUTE) &&
                image.contains(s->VirtualAddress, s->Misc.VirtualSize)) {
                text = {s->VirtualAddress, s->VirtualAddress + s->Misc.VirtualSize};
                break;
            }
        }
    }
    ~GameImage() {
        if (data) UnmapViewOfFile(data);
    }
    GameImage(GameImage const&) = delete;
    GameImage& operator=(GameImage const&) = delete;

    bool matchesLoadedImage(Byte const* image) const {
        if (!image || !text) return false;
        auto dos = reinterpret_cast<IMAGE_DOS_HEADER const*>(image);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) return false;
        auto pe = reinterpret_cast<IMAGE_NT_HEADERS64 const*>(image + dos->e_lfanew);
        if (pe->Signature != IMAGE_NT_SIGNATURE || pe->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
            pe->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC || pe->OptionalHeader.SizeOfImage < text.end)
            return false;
        auto s = IMAGE_FIRST_SECTION(pe);
        for (unsigned i = 0; i < pe->FileHeader.NumberOfSections; ++i, ++s)
            if (!std::memcmp(s->Name, ".text", 6))
                return s->VirtualAddress == text.begin && s->Misc.VirtualSize == text.end - text.begin &&
                       (s->Characteristics & IMAGE_SCN_MEM_EXECUTE);
        return false;
    }

    Range function(Rva at) const {
        if (!text.contains(at)) return {};
        auto it = std::upper_bound(functions.begin(), functions.end(), at,
                                   [](Rva key, auto const& f) { return key < f.BeginAddress; });
        if (it == functions.begin()) return {};
        --it;
        Range r{it->BeginAddress, it->EndAddress};
        return r.contains(at) && text.contains(r.begin, r.end - r.begin) ? r : Range{};
    }
    bool bytes(Rva at, std::initializer_list<Byte> pattern) const {
        return text.contains(at, pattern.size()) && std::memcmp(data + at, pattern.begin(), pattern.size()) == 0;
    }
    Rva rel32(Rva operand) const {
        std::int32_t delta{};
        std::memcpy(&delta, data + operand, sizeof(delta));
        return operand + 4 + delta;
    }

    // MCAPI 给出入口时只查该函数。没有入口时对 .text 做一次有界查找。
    template <class Visit> bool find(Rva entry, std::initializer_list<Byte> key, Visit visit) const {
        Range r = entry ? function(entry) : text;
        if (!r || (entry && r.begin != entry) || !key.size()) return false;
        for (Rva pos = r.begin; r.contains(pos, key.size());) {
            auto hit =
                static_cast<Byte const*>(std::memchr(data + pos, *key.begin(), r.end - pos - key.size() + 1));
            if (!hit) break;
            pos = static_cast<Rva>(hit - data);
            if (bytes(pos, key)) {
                auto f = entry ? r : function(pos);
                if (f.contains(pos, key.size()) && !visit(pos, f)) return false;
            }
            ++pos;
        }
        return true;
    }
};
} // namespace magic
