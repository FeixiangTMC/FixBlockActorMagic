#pragma once

#include "patches/PistonBlockActor_SpawnMovingBlocks.h"
#include "patches/LevelChunk_TickBlockEntities.h"
#include "patches/EndDecorationBlockSource_SetBlock.h"
#include "patches/LevelChunk_FixupCorruptedBlockActors.h"
#include "patches/TheEndGenerator_DecorationPostProcessChunk.h"

#include <algorithm>
#include <bit>
#include <intrin.h>

namespace magic {

// 按注册顺序启用，按相反顺序恢复。每个函数可以包含一个或多个修改位置。
template <std::size_t... N>
consteval auto collectSites(std::array<Site, N> const&... groups) {
    std::array<Site, (N + ...)> result{};
    auto next = result.begin();
    ((next = std::copy(groups.begin(), groups.end(), next)), ...);
    return result;
}

inline constexpr auto sites = collectSites(
    patches::spawnMovingBlocks,
    patches::tickBlockEntities,
    patches::endSetBlock,
    patches::fixupCorruptedBlockActors,
    patches::decorationPostProcessChunk
);

static_assert([] {
    for (auto const& s : sites) if (s.rva % 16 != 0) return false;
    return true;
}());

inline bool matchesClient(Byte const* image) {
    if (!image) return false;
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER const*>(image);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 ||
        size_t(dos->e_lfanew) + sizeof(IMAGE_NT_HEADERS64) + sizeof(IMAGE_SECTION_HEADER) > 0x1000)
        return false;
    auto* pe = reinterpret_cast<IMAGE_NT_HEADERS64 const*>(image + dos->e_lfanew);
    if (pe->Signature != IMAGE_NT_SIGNATURE || pe->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64
        || pe->FileHeader.SizeOfOptionalHeader != sizeof(IMAGE_OPTIONAL_HEADER64)
        || pe->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC
        || pe->FileHeader.TimeDateStamp != 0x6AA482FD || !pe->FileHeader.NumberOfSections)
        return false;

    // LeviLauncher can append sections. Validate the original .text layout, not total image size.
    auto const* code = IMAGE_FIRST_SECTION(pe);
    return std::memcmp(code->Name, ".text", 6) == 0
        && (code->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0
        && code->VirtualAddress == 0x1000 && code->Misc.VirtualSize == 0x0E5A5AB6
        && pe->OptionalHeader.SizeOfImage >= code->VirtualAddress + code->Misc.VirtualSize;
}

class Patches {
    struct State {
        bool owned{};
        DWORD restoreProtection{};
        bool pendingFlush{};
    };
    std::array<State, sites.size()> state{};

    static bool finish(Byte* address, State& s) {
        DWORD ignored{};
        if (s.restoreProtection && VirtualProtect(address, sizeof(Block), s.restoreProtection, &ignored))
            s.restoreProtection = 0;
        if (s.pendingFlush && FlushInstructionCache(GetCurrentProcess(), address, sizeof(Block)))
            s.pendingFlush = false;
        return !s.restoreProtection && !s.pendingFlush;
    }

    bool change(Byte* image, size_t i, bool enable) {
        auto& s = state[i];
        auto const& site = sites[i];
        auto* address = image + site.rva;
        if (!finish(address, s)) return false;
        if (s.owned == enable) return true;

        // Compare the full window again at write time. Never overwrite another mod's change.
        using Words = std::array<LONG64, 2>;
        alignas(16) auto expected = std::bit_cast<Words>(enable ? site.original : site.patched);
        auto desired = std::bit_cast<Words>(enable ? site.patched : site.original);
        DWORD previous{};
        if (!VirtualProtect(address, sizeof(Block), PAGE_EXECUTE_READWRITE, &previous)) return false;
        s.restoreProtection = previous;
        bool changed = _InterlockedCompareExchange128(
            reinterpret_cast<volatile LONG64*>(address), desired[1], desired[0], expected.data()
        ) != 0;
        if (changed) {
            s.owned = enable;
            s.pendingFlush = true;
        }
        return finish(address, s) && changed;
    }

public:
    // A null result means success. The returned name identifies a conflicting or unwritable site.
    char const* disable(Byte* image) {
        char const* failed = nullptr;
        for (size_t i = sites.size(); i-- > 0;)
            if (!change(image, i, false)) failed = sites[i].name;
        return failed;
    }

    char const* enable(Byte* image) {
        if (!matchesClient(image) || !IsProcessorFeaturePresent(PF_COMPARE_EXCHANGE128))
            return "Minecraft.Windows.exe 1.26.51.1 / CMPXCHG16B";
        if (!patches::matchesDecorationChecks(image) || !patches::matchesSetBlockPath(image))
            return "End decoration checks or setBlock forwarding path";
        for (size_t i = 0; i < sites.size(); ++i) {
            auto const& site = sites[i];
            auto expected = state[i].owned ? site.patched : site.original;
            if (std::memcmp(image + site.rva, expected.data(), expected.size()) != 0) return site.name;
        }
        for (size_t i = 0; i < sites.size(); ++i) {
            if (!change(image, i, true)) {
                if (disable(image)) return "rollback failed; restart Minecraft";
                return sites[i].name;
            }
        }
        return nullptr;
    }
};
} // namespace magic
