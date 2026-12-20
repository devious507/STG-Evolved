// SPDX-License-Identifier: GPL-3.0-or-later
#include "stg/feasibility/socket_runtime.h"
#define STG_DISCOVERY_TEST
#include "../src/interface_discovery.cpp"
#include <QtTest/QTest>
using namespace stg::feasibility;
namespace {
enum class Mode { normal, unsupported, authorization, nonIncreasing, earlierOutside, timeout, v1Optional, multiBatch, badBatch } mode;
bool fakeQuery(void*, int command, const std::vector<oid>& name, Reply& reply,
               const std::atomic_bool&, std::chrono::steady_clock::time_point) {
    if (mode == Mode::timeout) return false;
    reply.done = true; reply.operation = NETSNMP_CALLBACK_OP_RECEIVED_MESSAGE;
    if (command == SNMP_MSG_GETBULK && mode != Mode::earlierOutside && mode != Mode::nonIncreasing) {
        std::atomic_bool unused{false}; auto next = name;
        for (int i = 0; i < 20; ++i) {
            Reply value;
            fakeQuery(nullptr, SNMP_MSG_GETNEXT, next, value, unused, {});
            if (value.error) { reply.error = value.error; return true; }
            reply.values.push_back(value); next = value.name;
            if (mode == Mode::badBatch && i == 2) reply.values.back().name = reply.values.front().name;
            if (!next.empty() && next[0] == 2) break;
        }
        return true;
    }
    if (command == SNMP_MSG_GET) {
        reply.name = name;
        if (mode == Mode::authorization) reply.error = SNMP_ERR_AUTHORIZATIONERROR;
        else if (name[name.size()-2] == 15 || (name.size() == 11 && name[name.size()-2] == 5)) { reply.type = ASN_GAUGE; reply.number = name[name.size()-2] == 15 ? 1000 : 100000000; }
        else reply.type = mode == Mode::unsupported ? SNMP_NOSUCHINSTANCE : ASN_COUNTER64;
        return true;
    }
    if (mode == Mode::earlierOutside) { reply.name = {1,3,6,1,2,1,1}; reply.type = ASN_INTEGER; return true; }
    const bool extended = name[6] == 31;
    const std::size_t prefix = extended ? 11 : 10;
    const oid column = name[prefix - 1];
    if (mode == Mode::v1Optional && extended) { reply.error = SNMP_ERR_NOSUCHNAME; return true; }
    if (mode == Mode::nonIncreasing && name.size() > prefix) { reply.name = name; reply.type = ASN_INTEGER; reply.number = 1; return true; }
    const oid next = name.size() == prefix ? 1 : name.back() + 1;
    reply.name.assign(name.begin(), name.begin() + prefix);
    if (next > (mode == Mode::multiBatch || mode == Mode::badBatch ? 25 : 3)) { reply.name[0] = 2; reply.type = ASN_INTEGER; return true; }
    reply.name.push_back(next);
    if ((!extended && column == 2) || (extended && column == 1)) { reply.type = ASN_OCTET_STR; reply.text = "interface" + std::to_string(next); }
    else { reply.type = ASN_INTEGER; reply.number = column == 7 ? (next == 2 ? 2 : 1) : column == 8 ? (next == 3 ? 2 : 1) : column == 5 ? 100000000 : 1000; }
    return true;
}
}
class DiscoveryTest : public QObject {
    Q_OBJECT
    stg::feasibility::SocketRuntime sockets;
private slots:
    void initTestCase() { QVERIFY(sockets.ready()); }
    void controlledWalk() {
        ProbeRequest request; request.target = "127.0.0.1:1161"; request.community = "public";
        std::atomic_bool cancel{false}; queryOverride = fakeQuery;
        mode = Mode::normal; auto result = discoverInterfaces(request, cancel);
        QCOMPARE(result.state, ProbeState::ok); QCOMPARE(result.interfaces.size(), std::size_t(1));
        QCOMPARE(result.interfaces[0].index, std::uint32_t(1));
        result = inspectInterface(request, result.interfaces[0], cancel); QVERIFY(result.interfaces[0].high_capacity);
        QCOMPARE(*result.interfaces[0].maximum_bytes_per_second, 125000000.0);
        mode = Mode::unsupported; result = inspectInterface(request, result.interfaces[0], cancel);
        QCOMPARE(result.state, ProbeState::ok); QVERIFY(!result.interfaces[0].high_capacity);
        mode = Mode::authorization; QCOMPARE(inspectInterface(request, result.interfaces[0], cancel).state, ProbeState::protocol_error);
        mode = Mode::nonIncreasing; QCOMPARE(discoverInterfaces(request, cancel).state, ProbeState::malformed_response);
        mode = Mode::earlierOutside; QCOMPARE(discoverInterfaces(request, cancel).state, ProbeState::malformed_response);
        mode = Mode::multiBatch; result = discoverInterfaces(request, cancel);
        QCOMPARE(result.state, ProbeState::ok); QCOMPARE(result.interfaces.size(), std::size_t(23));
        QCOMPARE(result.interfaces.back().index, std::uint32_t(25));
        mode = Mode::badBatch; QCOMPARE(discoverInterfaces(request, cancel).state, ProbeState::malformed_response);
        mode = Mode::timeout; QCOMPARE(discoverInterfaces(request, cancel).state, ProbeState::timeout);
        mode = Mode::v1Optional; request.version = SnmpVersion::v1; result = discoverInterfaces(request, cancel);
        QCOMPARE(result.state, ProbeState::ok); QCOMPARE(result.interfaces.size(), std::size_t(1));
        result = inspectInterface(request, result.interfaces[0], cancel);
        QVERIFY(!result.interfaces[0].high_capacity); QCOMPARE(*result.interfaces[0].maximum_bytes_per_second, 12500000.0);
        cancel.store(true); QCOMPARE(discoverInterfaces(request, cancel).state, ProbeState::cancelled);
        queryOverride = nullptr;
    }
};
QTEST_APPLESS_MAIN(DiscoveryTest)
#include "test_discovery.moc"
