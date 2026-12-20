// SPDX-License-Identifier: GPL-3.0-or-later
// Include the transport implementation to exercise its actual response callback.
#include "../src/net_snmp_probe.cpp"
#include <QtTest/QTest>

class ResponseOidTest final : public QObject {
    Q_OBJECT
private slots:
    void rejects_substituted_and_reordered_oids() {
        using namespace stg::feasibility;
        const std::array<std::vector<oid>, 3> expected{{
            {1,3,6,1,2,1,2,2,1,10,1}, {1,3,6,1,2,1,2,2,1,16,1}, {1,3,6,1,2,1,1,3,0}}};
        for (int scenario = 0; scenario < 6; ++scenario) {
            PendingResponse pending{};
            pending.expected_oids = expected;
            auto actual = expected;
            if (scenario == 1) actual[0].back() = 2;
            if (scenario == 2) std::swap(actual[0], actual[1]);
            netsnmp_pdu* response = snmp_pdu_create(SNMP_MSG_RESPONSE);
            response->errstat = SNMP_ERR_NOERROR;
            const unsigned long value = 42;
            const std::size_t count = scenario == 4 ? 2 : scenario == 5 ? 1 : 3;
            for (std::size_t i = 0; i < count; ++i) {
                snmp_pdu_add_variable(response, actual[i].data(), actual[i].size(),
                                      i == 2 && scenario != 3 ? ASN_TIMETICKS : ASN_COUNTER,
                                      reinterpret_cast<const u_char*>(&value), sizeof(value));
            }
            response_callback(NETSNMP_CALLBACK_OP_RECEIVED_MESSAGE, nullptr, 0, response, &pending);
            snmp_free_pdu(response);
            QCOMPARE(pending.result.state, scenario == 0 || scenario == 3 || scenario == 4 ? ProbeState::ok : ProbeState::malformed_response);
            if (scenario == 3 || scenario == 4) QVERIFY(!pending.result.uptime_ticks.has_value());
        }
    }
};
QTEST_APPLESS_MAIN(ResponseOidTest)
#include "test_response_oid.moc"
