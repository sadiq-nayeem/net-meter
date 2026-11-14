#pragma once
#include "core/INetworkProvider.h"

namespace netmeter {
class LinuxNetworkProvider final : public INetworkProvider {
public:
    NetworkSnapshot snapshot() override;
};
} // namespace netmeter
