// SPDX-License-Identifier: GPL-3.0-or-later
#include "stg/feasibility/rate_engine.h"
#include <QtTest/QTest>
using namespace stg::feasibility;
class RateEngineTest : public QObject {
    Q_OBJECT
private slots:
    void precision_and_reset() {
        RateEngine engine;
        ProbeResult r;
        r.state = ProbeState::ok;
        r.counters = {CounterValue{9007199254740993ULL, true}, CounterValue{100, true}};
        r.uptime_ticks = 100;
        QCOMPARE(engine.accept(r, 1000).state, RateSample::State::baseline);
        r.counters[0]->value++;
        r.counters[1]->value += 500;
        r.uptime_ticks = 300;
        auto sample = engine.accept(r, 3000);
        QCOMPARE(sample.state, RateSample::State::valid);
        QCOMPARE(sample.bytes_per_second[0], 0.5);
        QCOMPARE(sample.bytes_per_second[1], 250.0);
        r.state = ProbeState::timeout;
        QCOMPARE(engine.accept(r, 4000).state, RateSample::State::invalid);
        r.state = ProbeState::ok;
        QCOMPARE(engine.accept(r, 5000).state, RateSample::State::baseline);
    }
};
QTEST_APPLESS_MAIN(RateEngineTest)
#include "test_rate_engine.moc"
