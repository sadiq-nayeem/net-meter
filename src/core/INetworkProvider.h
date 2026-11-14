#pragma once
#include "NetworkTypes.h"
#include <memory>

namespace netmeter {
class INetworkProvider {
public:
    virtual ~INetworkProvider() = default;
    virtual NetworkSnapshot snapshot() = 0;
};

std::unique_ptr<INetworkProvider> makeNetworkProvider();
} // namespace netmeter
