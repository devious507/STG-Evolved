// SPDX-License-Identifier: GPL-3.0-or-later
#include "stg/feasibility/interface_discovery.h"
#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>
#if defined(_WIN32) && (defined(min) || defined(max))
#error "Windows min/max macros must be disabled"
#endif
#include <algorithm>
#include <chrono>
#include <map>
#ifndef _WIN32
#include <sys/select.h>
#endif

namespace stg::feasibility {
std::optional<double> interfaceSpeed(std::optional<std::uint32_t> high_mbps,
                                     std::optional<std::uint32_t> speed_bits) {
    if (high_mbps && *high_mbps > 0) return static_cast<double>(*high_mbps) * 1000000.0 / 8.0;
    if (speed_bits && *speed_bits > 0 && *speed_bits < UINT32_MAX)
        return static_cast<double>(*speed_bits) / 8.0;
    return std::nullopt;
}

namespace {
struct Reply {
    bool done = false;
    int operation = 0;
    long error = 0;
    int type = 0;
    std::vector<oid> name;
    std::string text;
    std::optional<std::uint32_t> number;
    std::vector<Reply> values;
};
int receive(int operation, netsnmp_session*, int, netsnmp_pdu* pdu, void* context) {
    auto& reply = *static_cast<Reply*>(context);
    reply.done = true; reply.operation = operation;
    if (!pdu) return 1;
    reply.error = pdu->errstat;
    for (auto* value = pdu->variables; value; value = value->next_variable) {
        Reply entry; entry.type = value->type;
        entry.name.assign(value->name, value->name + value->name_length);
        if (value->type == ASN_OCTET_STR && value->val.string)
            entry.text.assign(reinterpret_cast<const char*>(value->val.string), value->val_len);
        if ((value->type == ASN_INTEGER || value->type == ASN_GAUGE || value->type == ASN_COUNTER) && value->val.integer)
            entry.number = static_cast<std::uint32_t>(*value->val.integer);
        reply.values.push_back(std::move(entry));
        if (reply.values.size() > 20) break;
    }
    if (reply.values.size() == 1) {
        reply.type = reply.values[0].type; reply.name = reply.values[0].name;
        reply.text = reply.values[0].text; reply.number = reply.values[0].number;
    }
    return 1;
}
bool getValue(void* session, int command, const std::vector<oid>& name, Reply& reply,
             const std::atomic_bool& cancelled, std::chrono::steady_clock::time_point deadline) {
    auto* pdu = snmp_pdu_create(command);
    if (!pdu) return false;
    if (command == SNMP_MSG_GETBULK) { pdu->non_repeaters = 0; pdu->max_repetitions = 20; }
    snmp_add_null_var(pdu, name.data(), name.size());
    if (!snmp_sess_async_send(session, pdu, receive, &reply)) { snmp_free_pdu(pdu); return false; }
    while (!reply.done && !cancelled.load() && std::chrono::steady_clock::now() < deadline) {
        int maxFd = 0, block = 0; fd_set fds; FD_ZERO(&fds); timeval timeout{};
        snmp_sess_select_info(session, &maxFd, &fds, &timeout, &block);
        auto wait = block ? std::chrono::microseconds(50000) :
            std::min(std::chrono::microseconds(50000), std::chrono::seconds(timeout.tv_sec) + std::chrono::microseconds(timeout.tv_usec));
        timeval tv{static_cast<decltype(timeval{}.tv_sec)>(wait.count() / 1000000),
                   static_cast<decltype(timeval{}.tv_usec)>(wait.count() % 1000000)};
        int ready = select(maxFd, &fds, nullptr, nullptr, &tv);
        if (ready > 0) snmp_sess_read(session, &fds);
        else if (ready == 0) snmp_sess_timeout(session);
        else return false;
    }
    return reply.done && reply.operation == NETSNMP_CALLBACK_OP_RECEIVED_MESSAGE;
}
#ifdef STG_DISCOVERY_TEST
using Query = bool (*)(void*, int, const std::vector<oid>&, Reply&, const std::atomic_bool&, std::chrono::steady_clock::time_point);
Query queryOverride = nullptr;
#endif
bool query(void* session, int command, const std::vector<oid>& name, Reply& reply,
           const std::atomic_bool& cancelled, std::chrono::steady_clock::time_point deadline) {
#ifdef STG_DISCOVERY_TEST
    if (queryOverride) return queryOverride(session, command, name, reply, cancelled, deadline);
#endif
    return getValue(session, command, name, reply, cancelled, deadline);
}
struct Row {
    std::string description, name;
    std::optional<std::uint32_t> admin, oper, speed, high;
};
}

DiscoveryResult discoverInterfaces(const ProbeRequest& request, const std::atomic_bool& cancelled) {
    if (cancelled.load()) return {ProbeState::cancelled, {}, "Discovery cancelled"};
    netsnmp_session config{}; snmp_sess_init(&config);
    config.peername = const_cast<char*>(request.target.c_str());
    config.version = request.version == SnmpVersion::v1 ? SNMP_VERSION_1 : SNMP_VERSION_2c;
    config.community = reinterpret_cast<u_char*>(const_cast<char*>(request.community.data()));
    config.community_len = request.community.size(); config.retries = 0;
    config.timeout = static_cast<long>(std::min<std::uint32_t>(request.timeout_ms, 30000)) * 1000L;
    void* session = snmp_sess_open(&config);
    if (!session) return {ProbeState::transport_error, {}, "Unable to open discovery session"};
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    std::map<std::uint32_t, Row> rows;
    const std::array<std::vector<oid>, 4> columns{{
        {1,3,6,1,2,1,2,2,1,2}, {1,3,6,1,2,1,31,1,1,1,1},
        {1,3,6,1,2,1,2,2,1,7}, {1,3,6,1,2,1,2,2,1,8}}};
    for (std::size_t column = 0; column < columns.size(); ++column) {
        auto current = columns[column]; bool finished = false;
        for (int count = 0; count < 4096; ++count) {
            Reply reply;
            const int command = request.version == SnmpVersion::v2c ? SNMP_MSG_GETBULK : SNMP_MSG_GETNEXT;
            if (!query(session, command, current, reply, cancelled, deadline)) {
                snmp_sess_close(session);
                if (cancelled.load()) return {ProbeState::cancelled, {}, "Discovery cancelled"};
                if (std::chrono::steady_clock::now() >= deadline) return {ProbeState::timeout, {}, "Discovery exceeded its 30-second limit"};
                return {ProbeState::timeout, {}, "No response to an interface discovery request"};
            }
            if (reply.error == SNMP_ERR_NOSUCHNAME && request.version == SnmpVersion::v1) { finished = true; break; }
            if (reply.error != SNMP_ERR_NOERROR) { snmp_sess_close(session); return {ProbeState::protocol_error, {}, "Invalid discovery response"}; }
            if (reply.values.empty() && !reply.name.empty()) reply.values.push_back(reply);
            if (reply.values.empty() || reply.values.size() > 20) { snmp_sess_close(session); return {ProbeState::malformed_response, {}, "Invalid discovery batch"}; }
            for (auto& value : reply.values) {
            if (value.name.empty()) { snmp_sess_close(session); return {ProbeState::malformed_response, {}, "Empty discovery OID"}; }
            if (value.type != SNMP_ENDOFMIBVIEW && snmp_oid_compare(value.name.data(), value.name.size(), current.data(), current.size()) <= 0) {
                snmp_sess_close(session); return {ProbeState::malformed_response, {}, "Invalid discovery OID order"};
            }
            if (value.type == SNMP_ENDOFMIBVIEW || value.name.size() < columns[column].size() ||
                !std::equal(columns[column].begin(), columns[column].end(), value.name.begin())) { finished = true; break; }
            if (value.name.size() != columns[column].size() + 1 || value.name.back() == 0 || value.name.back() > UINT32_MAX) {
                snmp_sess_close(session); return {ProbeState::malformed_response, {}, "Invalid discovery OID"};
            }
            auto& row = rows[static_cast<std::uint32_t>(value.name.back())];
            if (column == 0 && value.type == ASN_OCTET_STR) row.description = value.text;
            if (column == 1 && value.type == ASN_OCTET_STR) row.name = value.text;
            if (column == 2) row.admin = value.number;
            if (column == 3) row.oper = value.number;
            if (column == 4) row.speed = value.number;
            if (column == 5) row.high = value.number;
            current = std::move(value.name);
            if (rows.size() > 4096) { snmp_sess_close(session); return {ProbeState::protocol_error, {}, "Interface discovery limit reached"}; }
            }
            if (finished) break;
        }
        if (!finished) { snmp_sess_close(session); return {ProbeState::protocol_error, {}, "Interface discovery limit reached"}; }
    }
    DiscoveryResult output; output.state = ProbeState::ok;
    for (const auto& [index, row] : rows) {
        if (!row.admin || !row.oper) { snmp_sess_close(session); return {ProbeState::malformed_response, {}, "Interface status is incomplete"}; }
        if (*row.admin != 1 || *row.oper != 1) continue;
        if (cancelled.load() || std::chrono::steady_clock::now() >= deadline) { snmp_sess_close(session); return {ProbeState::cancelled, {}, "Discovery cancelled or timed out"}; }
        output.interfaces.push_back({index, row.name, row.description, std::nullopt, false});
    }
    snmp_sess_close(session); return output;
}

DiscoveryResult inspectInterface(const ProbeRequest& request, InterfaceInfo entry, const std::atomic_bool& cancelled) {
    if (cancelled.load()) return {ProbeState::cancelled, {}, "Cancelled"};
    netsnmp_session config{}; snmp_sess_init(&config);
    config.peername = const_cast<char*>(request.target.c_str());
    config.version = request.version == SnmpVersion::v1 ? SNMP_VERSION_1 : SNMP_VERSION_2c;
    config.community = reinterpret_cast<u_char*>(const_cast<char*>(request.community.data())); config.community_len = request.community.size();
    config.retries = 0; config.timeout = static_cast<long>(std::min<std::uint32_t>(request.timeout_ms, 30000)) * 1000L;
    void* session = snmp_sess_open(&config); if (!session) return {ProbeState::transport_error, {}, "Unable to open session"};
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    std::optional<std::uint32_t> high, speed;
    const std::array<std::vector<oid>, 4> names{{
        {1,3,6,1,2,1,31,1,1,1,15,entry.index}, {1,3,6,1,2,1,2,2,1,5,entry.index},
        {1,3,6,1,2,1,31,1,1,1,6,entry.index}, {1,3,6,1,2,1,31,1,1,1,10,entry.index}}};
    entry.high_capacity = request.version == SnmpVersion::v2c;
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (request.version == SnmpVersion::v1 && i != 1) continue;
        Reply response;
        if (!query(session, SNMP_MSG_GET, names[i], response, cancelled, deadline)) {
            snmp_sess_close(session); return {cancelled.load() ? ProbeState::cancelled : ProbeState::transport_error, {}, "Interface detail request failed"};
        }
        if (response.error == SNMP_ERR_NOSUCHNAME && request.version == SnmpVersion::v1) continue;
        if (response.error != SNMP_ERR_NOERROR || response.name != names[i]) { snmp_sess_close(session); return {ProbeState::protocol_error, {}, "Invalid interface detail response"}; }
        const bool absent = response.type == SNMP_NOSUCHOBJECT || response.type == SNMP_NOSUCHINSTANCE;
        if (i < 2) { if (!absent && !response.number) { snmp_sess_close(session); return {ProbeState::malformed_response, {}, "Invalid speed value"}; } if (i == 0) high = response.number; else speed = response.number; }
        else if (absent) entry.high_capacity = false;
        else if (response.type != ASN_COUNTER64) { snmp_sess_close(session); return {ProbeState::malformed_response, {}, "Invalid counter type"}; }
    }
    snmp_sess_close(session); entry.maximum_bytes_per_second = interfaceSpeed(high, speed);
    return {ProbeState::ok, {entry}, {}};
}
}
