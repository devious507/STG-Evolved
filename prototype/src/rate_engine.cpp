// SPDX-License-Identifier: GPL-3.0-or-later
#include "stg/feasibility/rate_engine.h"
#include <algorithm>
#include <cmath>

namespace stg::feasibility {
RateSample RateEngine::accept(const ProbeResult& result, std::int64_t now) {
    if (result.state != ProbeState::ok || !result.counters[0] || !result.counters[1]) {
        reset();
        return {};
    }
    if (!previous_) {
        previous_ = Baseline{result, now};
        return {RateSample::State::baseline, {}};
    }
    const auto& old = *previous_;
    const double local = static_cast<double>(now) - static_cast<double>(old.time_ms);
    if (local <= 0) { reset(); return {}; }
    double elapsed = local;
    if (old.result.uptime_ticks && result.uptime_ticks) {
        const auto before = *old.result.uptime_ticks;
        const auto after = *result.uptime_ticks;
        const std::uint64_t ticks = after >= before ? after - before :
            (std::uint64_t{1} << 32) - before + after;
        const double device = static_cast<double>(ticks) * 10.0;
        const bool agrees = std::abs(device - local) <= std::max(250.0, local * 0.25);
        if (after < before && !agrees) { reset(); return {}; }
        if (agrees && device > 0) elapsed = device;
    }
    RateSample sample{RateSample::State::valid, {}};
    for (std::size_t i = 0; i < 2; ++i) {
        const auto& a = *old.result.counters[i];
        const auto& b = *result.counters[i];
        if (a.is_counter64 != b.is_counter64) { reset(); return {}; }
        std::uint64_t delta;
        if (b.value < a.value) {
            if (a.is_counter64 || !limits_[i] || !std::isfinite(*limits_[i]) || *limits_[i] <= 0 ||
                a.value > UINT32_MAX || b.value > UINT32_MAX) { reset(); return {}; }
            constexpr std::uint64_t modulus = std::uint64_t{1} << 32;
            delta = modulus - a.value + b.value;
            const long double credible = static_cast<long double>(*limits_[i]) * static_cast<long double>(elapsed) / 1000.0L;
            if (credible < static_cast<long double>(delta) || credible >= static_cast<long double>(delta) + modulus) { reset(); return {}; }
        } else delta = b.value - a.value;
        sample.bytes_per_second[i] = static_cast<double>(delta) * 1000.0 / elapsed;
    }
    previous_ = Baseline{result, now};
    return sample;
}
}
