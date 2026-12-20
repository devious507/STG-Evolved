// SPDX-License-Identifier: GPL-3.0-or-later
#include "stg/feasibility/socket_runtime.h"
#include "stg/feasibility/net_snmp_probe.h"

#include <QtTest/QTest>

#include <atomic>
#include <chrono>
#include <future>
#include <thread>

using namespace std::chrono_literals;

class CancellationTest final : public QObject {
    Q_OBJECT
    stg::feasibility::SocketRuntime sockets;

private slots:
    void initTestCase() { QVERIFY(sockets.ready()); }
    void stops_a_silent_request_without_waiting_for_transport_timeout() {
        std::atomic_bool cancelled{false};
        stg::feasibility::ProbeRequest request;
        request.target = "127.0.0.1:1162"; // Deliberately unused loopback UDP endpoint.
        request.community = "public";
        request.timeout_ms = 60'000;
        request.measurement_oids = {
            "1.3.6.1.2.1.2.2.1.10.1",
            "1.3.6.1.2.1.2.2.1.16.1",
        };

        const auto started = std::chrono::steady_clock::now();
        auto pending = std::async(std::launch::async, [&] {
            return stg::feasibility::NetSnmpProbe::get(request, cancelled);
        });
        std::this_thread::sleep_for(100ms);
        cancelled.store(true);

        QVERIFY2(pending.wait_for(500ms) == std::future_status::ready,
                 "cancellation must not wait for the configured 60-second transport timeout");
        const auto result = pending.get();
        QCOMPARE(result.state, stg::feasibility::ProbeState::cancelled);
        QVERIFY(std::chrono::steady_clock::now() - started < 750ms);
    }
};

QTEST_APPLESS_MAIN(CancellationTest)
#include "test_cancellation.moc"
