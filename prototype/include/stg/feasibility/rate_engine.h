// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "stg/feasibility/net_snmp_probe.h"
#include <array>
#include <cstdint>
#include <optional>

namespace stg::feasibility {
struct RateSample {
    enum class State { baseline, valid, invalid } state{State::invalid};
    std::array<double, 2> bytes_per_second{};
};

class RateEngine {
public:
    RateSample accept(const ProbeResult& result, std::int64_t monotonic_ms);
    void reset() noexcept { previous_.reset(); }
    void setMaximumCredibleRates(std::array<std::optional<double>, 2> rates) { limits_ = rates; reset(); }
private:
    struct Baseline { ProbeResult result; std::int64_t time_ms; };
    std::optional<Baseline> previous_;
    std::array<std::optional<double>, 2> limits_{};
};
}
