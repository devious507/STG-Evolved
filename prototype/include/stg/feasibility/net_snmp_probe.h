// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <string>

namespace stg::feasibility {

enum class SnmpVersion { v1, v2c };

struct ProbeRequest {
    std::string target;
    std::string community;
    SnmpVersion version{SnmpVersion::v2c};
    std::array<std::string, 2> measurement_oids;
    std::string uptime_oid{"1.3.6.1.2.1.1.3.0"};
    std::uint32_t timeout_ms{3000};
};

enum class ProbeState { ok, timeout, cancelled, transport_error, protocol_error, malformed_response };

struct CounterValue {
    std::uint64_t value{};
    bool is_counter64{};
};

struct ProbeResult {
    ProbeState state{ProbeState::transport_error};
    std::array<std::optional<CounterValue>, 2> counters;
    std::optional<std::uint32_t> uptime_ticks;
    std::string diagnostic;
};

class NetSnmpProbe final {
public:
    // Runs only on a non-UI worker thread. The caller owns cancellation storage.
    static ProbeResult get(const ProbeRequest& request, const std::atomic_bool& cancellation_requested);

    // Kept public for deterministic boundary tests; this never converts through floating point.
    static std::uint64_t counter64_from_words(std::uint32_t high, std::uint32_t low) noexcept;
};

} // namespace stg::feasibility
