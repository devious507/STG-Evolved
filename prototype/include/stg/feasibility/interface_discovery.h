// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "stg/feasibility/net_snmp_probe.h"
#include <atomic>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace stg::feasibility {
struct InterfaceInfo {
    std::uint32_t index{};
    std::string name;
    std::string description;
    std::optional<double> maximum_bytes_per_second;
    bool high_capacity{};
};
struct DiscoveryResult {
    ProbeState state{ProbeState::transport_error};
    std::vector<InterfaceInfo> interfaces;
    std::string diagnostic;
};
std::optional<double> interfaceSpeed(std::optional<std::uint32_t> high_mbps,
                                     std::optional<std::uint32_t> speed_bits);
DiscoveryResult discoverInterfaces(const ProbeRequest&, const std::atomic_bool& cancelled);
DiscoveryResult inspectInterface(const ProbeRequest&, InterfaceInfo, const std::atomic_bool& cancelled);
}
