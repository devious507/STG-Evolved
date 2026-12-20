// SPDX-License-Identifier: GPL-3.0-or-later
#include "stg/feasibility/rate_engine.h"
#include <QtTest/QTest>
using namespace stg::feasibility;
class RateTimingTest : public QObject {
    Q_OBJECT
    static ProbeResult result(std::uint64_t counter, std::optional<std::uint32_t> uptime) {
        ProbeResult r; r.state = ProbeState::ok;
        r.counters = {CounterValue{counter, true}, CounterValue{counter, true}};
        r.uptime_ticks = uptime; return r;
    }
private slots:
    void counter32WrapPlausibility() {
        auto sample32 = [](std::uint32_t n, std::uint32_t uptime) {
            auto r = result(n, uptime); r.counters[0]->is_counter64 = false;
            r.counters[1] = CounterValue{100, true}; return r;
        };
        auto check = [&](std::optional<double> limit, RateSample::State expected) {
            RateEngine e; e.setMaximumCredibleRates({limit, std::nullopt});
            e.accept(sample32(4294967290U, 100), 1000);
            auto s = e.accept(sample32(4, 200), 2000);
            QCOMPARE(s.state, expected);
            if (expected == RateSample::State::valid) QCOMPARE(s.bytes_per_second[0], 10.0);
            else QCOMPARE(e.accept(sample32(5, 300), 3000).state, RateSample::State::baseline);
        };
        check(std::nullopt, RateSample::State::invalid);
        check(9.0, RateSample::State::invalid);
        check(10.0, RateSample::State::valid);
        check(4294967305.0, RateSample::State::valid);
        check(4294967306.0, RateSample::State::invalid);
    }
    void credibleLimitDoesNotCapIncrease() {
        RateEngine e; e.setMaximumCredibleRates({1.0, std::nullopt});
        auto a = result(10, 100); a.counters[0]->is_counter64 = false;
        auto b = result(1010, 200); b.counters[0]->is_counter64 = false;
        e.accept(a, 1000); auto s = e.accept(b, 2000);
        QCOMPARE(s.state, RateSample::State::valid);
        QCOMPARE(s.bytes_per_second[0], 1000.0);
    }
    void localFallback() {
        RateEngine e; e.accept(result(10, 100), 1000);
        auto s = e.accept(result(20, std::nullopt), 2000);
        QCOMPARE(s.state, RateSample::State::valid); QCOMPARE(s.bytes_per_second[0], 10.0);
    }
    void rebootResetsBaseline() {
        RateEngine e; e.accept(result(10, 10000), 1000);
        QCOMPARE(e.accept(result(20, 10), 2000).state, RateSample::State::invalid);
        QCOMPARE(e.accept(result(30, 110), 3000).state, RateSample::State::baseline);
    }
    void uptimeWrap() {
        RateEngine e; e.accept(result(10, 0xffffffceU), 1000);
        auto s = e.accept(result(20, 50), 2000);
        QCOMPARE(s.state, RateSample::State::valid); QCOMPARE(s.bytes_per_second[0], 10.0);
    }
    void counterDecreaseResets() {
        RateEngine e; e.accept(result(100, 100), 1000);
        QCOMPARE(e.accept(result(10, 200), 2000).state, RateSample::State::invalid);
        QCOMPARE(e.accept(result(20, 300), 3000).state, RateSample::State::baseline);
    }
};
QTEST_APPLESS_MAIN(RateTimingTest)
#include "test_rate_timing.moc"
