#include "Patches.h"
#include <ll/api/memory/Memory.h>
#include <ll/api/mod/RegisterHelper.h>
#include <mc/world/level/block/actor/PistonBlockActor.h>
#include <mc/world/level/chunk/LevelChunk.h>
#include <mc/world/level/levelgen/v1/TheEndGenerator.h>
#include <mc/world/level/BlockSource.h>
#include <mc/world/level/levelgen/v1/EndDecorationBlockSource.h>

namespace magic {
namespace {
Entries resolveEntries(GameImage const& game, Byte* image) {
    auto entry = [&](auto member) -> Rva {
        auto addr = reinterpret_cast<uintptr_t>(ll::memory::toFuncPtr(member));
        auto offset = addr - reinterpret_cast<uintptr_t>(image);
        // 部分加载器返回 DLL 内的跳板，此时用只读映像查找并校验唯一匹配。
        if (offset < game.text.begin || offset >= game.text.end) return 0;
        return static_cast<Rva>(offset);
    };
    Entries e{};
    e.piston = entry(&PistonBlockActor::_spawnMovingBlocks);
    e.tick = entry(&LevelChunk::tickBlockEntities);
    e.decoration = entry(&TheEndGenerator::$decorationPostProcessChunk);
    using Setter = bool (BlockSource::*)(BlockPos const&, ::Block const&, int, std::shared_ptr<BlockActor>,
                                         ActorBlockSyncMessage const*, BlockChangeContext const&);
    e.baseSet = entry(static_cast<Setter>(&BlockSource::setBlock));
#ifdef FBAM_END_SET_RVA
    e.endSet = FBAM_END_SET_RVA;
#else
    e.endSet = entry(&EndDecorationBlockSource::$setBlock);
#endif
#ifdef FBAM_FIXUP_RVA
    e.fixup = FBAM_FIXUP_RVA;
#else
    e.fixup = entry(&LevelChunk::_fixupCorruptedBlockActors);
#endif
    return e;
}
} // namespace

class Mod {
    ll::mod::NativeMod& self = *ll::mod::NativeMod::current();
    Byte* const image = reinterpret_cast<Byte*>(GetModuleHandleW(nullptr));
    Patches patches;

  public:
    static Mod& instance() {
        static Mod mod;
        return mod;
    }
    bool load() { return image != nullptr; }
    bool enable() {
        wchar_t path[32768]{};
        auto n = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
        if (!n || n >= std::size(path)) {
            self.getLogger().error("Cannot read the Minecraft executable path.");
            return false;
        }
        if (!supportedClient(path)) {
            auto const& v = client::version;
            self.getLogger().error("Expected Minecraft Windows {}.{}.{}.{}. Check the client file version.",
                                   v[0], v[1], v[2], v[3]);
            return false;
        }
        GameImage game(path);
        if (!game.text) {
            self.getLogger().error("Cannot map Minecraft Windows x64 for read-only verification.");
            return false;
        }
        auto entries = resolveEntries(game, image);
        if (auto* failure = patches.enable(image, game, entries)) {
            self.getLogger().error("Cannot enable FixBlockActorMagic. Check build or mod conflict at {}", failure);
            return false;
        }
        auto const& p = patches.current();
        self.getLogger().info("Enabled {} patches across 5 functions.", p.used);
        for (auto const& s : p.sites) {
            auto match = std::mismatch(s.original.begin(), s.original.end(), s.patched.begin());
            auto offset = match.first - s.original.begin();
            self.getLogger().debug("{} edit RVA {:#x}", s.name, s.rva + offset);
        }
        return true;
    }
    bool disable() {
        if (auto* failure = patches.disable(image)) {
            self.getLogger().error("Cannot restore {}. Restart Minecraft before opening another world.", failure);
            return false;
        }
        return true;
    }
    bool unload() { return disable(); }
};
} // namespace magic

LL_REGISTER_MOD(magic::Mod, magic::Mod::instance());
