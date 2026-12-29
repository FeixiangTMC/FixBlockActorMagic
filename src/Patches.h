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

inline char const* discover(GameImage const& game, Entries const& entries, Plan& result) {
    if (!game.text) return "invalid Windows x64 game image";
    Plan plan{};
    if (!patches::spawnMovingBlocks(game, entries, plan)) return "PistonBlockActor::_spawnMovingBlocks";
    if (!patches::tickBlockEntities(game, entries, plan)) return "LevelChunk::tickBlockEntities";
    if (!patches::endSetBlock(game, entries, plan)) return "EndDecorationBlockSource::setBlock";
    if (!patches::fixupCorruptedBlockActors(game, entries, plan)) return "LevelChunk::_fixupCorruptedBlockActors";
    if (!patches::decorationPostProcessChunk(game, entries, plan))
        return "TheEndGenerator::decorationPostProcessChunk";
    if (plan.used != plan.sites.size()) return "unexpected patch count";
    result = plan;
    return nullptr;
}

class Patches {
    Plan plan{};
    struct State {
        bool owned{};
        DWORD restoreProtection{};
        bool pendingFlush{};
    };
    std::array<State, std::tuple_size_v<decltype(plan.sites)>> state{};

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
        auto const& site = plan.sites[i];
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
        bool changed = _InterlockedCompareExchange128(reinterpret_cast<volatile LONG64*>(address), desired[1],
                                                      desired[0], expected.data()) != 0;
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
        for (size_t i = plan.used; i-- > 0;)
            if (!change(image, i, false)) failed = plan.sites[i].name;
        return failed;
    }

    char const* enable(Byte* image, GameImage const& game, Entries const& entries) {
        if (!game.matchesLoadedImage(image)) return "loaded .text layout";
        if (!IsProcessorFeaturePresent(PF_COMPARE_EXCHANGE128)) return "CMPXCHG16B";
        if (plan.used) {
            bool active = true;
            for (std::size_t i = 0; i < plan.used; ++i) {
                auto const& site = plan.sites[i];
                if (state[i].owned && std::memcmp(image + site.rva, site.patched.data(), sizeof(Block)))
                    return site.name;
                active &= state[i].owned;
            }
            if (active) return nullptr;
            for (auto const& s : state)
                if (s.owned || s.pendingFlush || s.restoreProtection) return "incomplete restore";
        }
        if (auto* failure = discover(game, entries, plan)) return failure;
        // 全部通过后再写入，禁止在加载器或其他模组改过的指令上叠加修改。
        for (auto const& site : plan.sites) {
            auto r = site.context;
            if (std::memcmp(image + site.rva, site.original.data(), sizeof(Block)) ||
                std::memcmp(image + r.begin, game.data + r.begin, r.end - r.begin))
                return site.name;
        }
        for (std::size_t i = 0; i < plan.used; ++i) {
            if (!change(image, i, true)) {
                if (disable(image)) return "rollback failed; restart Minecraft";
                return plan.sites[i].name;
            }
        }
        return nullptr;
    }
    Plan const& current() const { return plan; }
};
} // namespace magic
