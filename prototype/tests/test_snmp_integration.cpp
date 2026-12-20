// SPDX-License-Identifier: GPL-3.0-or-later
#include "stg/feasibility/socket_runtime.h"
#include "stg/feasibility/net_snmp_probe.h"

#include <QProcess>
#include <QtTest/QTest>

#include <atomic>

class SnmpIntegrationTest final : public QObject {
    Q_OBJECT
    stg::feasibility::SocketRuntime sockets;

private slots:
    void initTestCase() { QVERIFY(sockets.ready()); }
    void exact_three_oid_get_and_malformed_value_are_reported() {
        QProcess agent;
        agent.start(STG_SNMPD_EXECUTABLE, {"-f", "-Lo", "-C", "-c", STG_SNMPD_CONFIG});
        QVERIFY2(agent.waitForStarted(3000), qPrintable(agent.errorString()));
        QTest::qWait(100);

        std::atomic_bool cancelled{false};
        stg::feasibility::ProbeRequest request;
        request.target = "127.0.0.1:1161";
        request.community = "public";
        request.measurement_oids = {"1.3.6.1.2.1.2.2.1.10.1", "1.3.6.1.2.1.2.2.1.16.1"};

        const auto valid = stg::feasibility::NetSnmpProbe::get(request, cancelled);
        QCOMPARE(valid.state, stg::feasibility::ProbeState::ok);
        QVERIFY(valid.counters[0].has_value());
        QVERIFY(valid.counters[1].has_value());
        QVERIFY(valid.uptime_ticks.has_value());

        request.measurement_oids[1] = "1.3.6.1.2.1.1.1.0"; // sysDescr is not a counter.
        const auto malformed = stg::feasibility::NetSnmpProbe::get(request, cancelled);
        QCOMPARE(malformed.state, stg::feasibility::ProbeState::malformed_response);

        agent.terminate();
        QVERIFY(agent.waitForFinished(3000));
    }
};

QTEST_APPLESS_MAIN(SnmpIntegrationTest)
#include "test_snmp_integration.moc"
