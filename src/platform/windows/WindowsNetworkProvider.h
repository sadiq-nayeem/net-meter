#pragma once
#include "core/INetworkProvider.h"

namespace netmeter {
class WindowsNetworkProvider final : public INetworkProvider {
public:
    NetworkSnapshot snapshot() override;
};
} // namespace netmeter
