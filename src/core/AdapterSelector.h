#pragma once
#include "NetworkTypes.h"

namespace netmeter {
class AdapterSelector {
public:
    static const NetworkAdapter* select(const NetworkSnapshot& snapshot, const AdapterId& manualId);
};
} // namespace netmeter
