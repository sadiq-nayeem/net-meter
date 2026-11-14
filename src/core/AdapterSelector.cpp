#include "AdapterSelector.h"
#include <algorithm>

namespace netmeter {
const NetworkAdapter* AdapterSelector::select(const NetworkSnapshot& snapshot, const AdapterId& manualId) {
    const auto& adapters = snapshot.adapters;
    const auto byId = [&](const AdapterId& id) -> const NetworkAdapter* {
        const auto it = std::find_if(adapters.begin(), adapters.end(), [&](const auto& a) { return a.id == id; });
        return it == adapters.end() ? nullptr : &*it;
    };
    if (!manualId.empty())
        return byId(manualId);
    const auto* preferred = snapshot.primary ? byId(*snapshot.primary) : nullptr;
    if (preferred && preferred->up)
        return preferred;
    for (const auto& adapter : adapters)
        if (adapter.up && !adapter.loopback)
            return &adapter;
    if (preferred && !preferred->loopback)
        return preferred;
    for (const auto& adapter : adapters)
        if (!adapter.loopback)
            return &adapter;
    return nullptr;
}
} // namespace netmeter
