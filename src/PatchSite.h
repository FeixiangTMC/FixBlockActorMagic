#pragma once

#include <Windows.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace magic {
using Byte = std::uint8_t;
using Block = std::array<Byte, 16>;

struct Site {
    char const* name;
    DWORD       rva;    // 16-byte aligned window in Minecraft.Windows.exe 1.26.51.1
    Block       original;
    Block       patched;
};

template <unsigned offset, std::size_t N>
consteval Site makeSite(char const* name, DWORD rva, Block original, std::array<Byte, N> replacement) {
    static_assert(offset + N <= sizeof(Block));
    auto patched = original;
    for (size_t i = 0; i < N; ++i) patched[offset + i] = replacement[i];
    return {name, rva, original, patched};
}

inline constexpr std::array<Byte, 6> nop6{0x66, 0x0F, 0x1F, 0x44, 0x00, 0x00};
} // namespace magic
