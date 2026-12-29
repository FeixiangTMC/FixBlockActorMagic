#include "Patches.h"
#include <ll/api/mod/RegisterHelper.h>

namespace magic {
class Mod {
    ll::mod::NativeMod& self = *ll::mod::NativeMod::current();
    Byte* const image = reinterpret_cast<Byte*>(GetModuleHandleW(nullptr));
    Patches patches;

public:
    static Mod& instance() {
        static Mod mod;
        return mod;
    }
    bool load() {
        if (matchesClient(image)) return true;
        self.getLogger().error("Expected Minecraft Windows 1.26.51.1 x64 build timestamp and .text layout. No changes made.");
        return false;
    }
    bool enable() {
        if (auto* failure = patches.enable(image)) {
            self.getLogger().error("Cannot enable FixBlockActorMagic. Check build or mod conflict at {}", failure);
            return false;
        }
        self.getLogger().info("Enabled {} patches including all four TheEndGenerator checks.", sites.size());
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
