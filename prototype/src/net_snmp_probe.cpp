// SPDX-License-Identifier: GPL-3.0-or-later
#include "stg/feasibility/net_snmp_probe.h"

#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>

#if defined(_WIN32) && (defined(min) || defined(max))
#error "Windows min/max macros must be disabled"
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#ifndef _WIN32
#include <sys/select.h>
#endif
#include <vector>

namespace stg::feasibility {
namespace {

struct PendingResponse {
    ProbeResult result;
    std::array<std::vector<oid>, 3> expected_oids;
    bool complete{false};
};

std::optional<oid> parse_oid(const std::string& text, oid* destination, std::size_t* length) {
    if (snmp_parse_oid(text.c_str(), destination, length) == nullptr) {
        return std::nullopt;
    }
    return destination[0];
}

int response_callback(int operation, netsnmp_session*, int, netsnmp_pdu* response, void* magic) {
    auto& pending = *static_cast<PendingResponse*>(magic);
    pending.complete = true;

    if (operation == NETSNMP_CALLBACK_OP_TIMED_OUT) {
        pending.result.state = ProbeState::timeout;
        pending.result.diagnostic = "SNMP request timed out";
        return 1;
    }
    if (operation != NETSNMP_CALLBACK_OP_RECEIVED_MESSAGE || response == nullptr) {
        pending.result.state = ProbeState::transport_error;
        pending.result.diagnostic = "SNMP transport callback did not return a response";
        return 1;
    }
    if (response->errstat != SNMP_ERR_NOERROR) {
        pending.result.state = ProbeState::protocol_error;
        pending.result.diagnostic = snmp_errstring(response->errstat);
        return 1;
    }

    std::array<netsnmp_variable_list*, 3> values{};
    auto* variable = response->variables;
    for (auto& value : values) {
        value = variable;
        if (variable != nullptr) {
            variable = variable->next_variable;
        }
    }
    if (variable != nullptr || values[0] == nullptr || values[1] == nullptr) {
        pending.result.state = ProbeState::malformed_response;
        pending.result.diagnostic = "SNMP response did not contain two counters and optional uptime";
        return 1;
    }

    for (std::size_t index = 0; index < values.size(); ++index) {
        if (values[index] == nullptr) continue;
        const auto& expected = pending.expected_oids[index];
        if (expected.empty() || snmp_oid_compare(values[index]->name, values[index]->name_length,
                                                 expected.data(), expected.size()) != 0) {
            pending.result.state = ProbeState::malformed_response;
            pending.result.diagnostic = "SNMP response OID did not match the request";
            return 1;
        }
    }

    for (std::size_t index = 0; index < 2; ++index) {
        const auto* value = values[index];
        if (value->type == ASN_COUNTER64 && value->val.counter64 != nullptr) {
            pending.result.counters[index] = CounterValue{
                NetSnmpProbe::counter64_from_words(value->val.counter64->high, value->val.counter64->low), true};
        } else if (value->type == ASN_COUNTER && value->val.integer != nullptr) {
            pending.result.counters[index] = CounterValue{static_cast<std::uint32_t>(*value->val.integer), false};
        } else {
            pending.result.state = ProbeState::malformed_response;
            pending.result.diagnostic = "measurement OID was not Counter32 or Counter64";
            return 1;
        }
    }

    if (values[2] && values[2]->type == ASN_TIMETICKS && values[2]->val.integer != nullptr) {
        pending.result.uptime_ticks = static_cast<std::uint32_t>(*values[2]->val.integer);
    }
    pending.result.state = ProbeState::ok;
    return 1;
}

} // namespace

std::uint64_t NetSnmpProbe::counter64_from_words(std::uint32_t high, std::uint32_t low) noexcept {
    return (static_cast<std::uint64_t>(high) << 32U) | static_cast<std::uint64_t>(low);
}

ProbeResult NetSnmpProbe::get(const ProbeRequest& request, const std::atomic_bool& cancellation_requested) {
    if (cancellation_requested.load()) {
        return {ProbeState::cancelled, {}, std::nullopt, "cancelled before sending SNMP request"};
    }

    netsnmp_session session{};
    snmp_sess_init(&session);
    session.peername = const_cast<char*>(request.target.c_str());
    session.version = request.version == SnmpVersion::v1 ? SNMP_VERSION_1 : SNMP_VERSION_2c;
    session.community = reinterpret_cast<u_char*>(const_cast<char*>(request.community.data()));
    session.community_len = request.community.size();
    session.timeout = static_cast<long>(request.timeout_ms) * 1000L;
    session.retries = 0;

    void* handle = snmp_sess_open(&session);
    if (handle == nullptr) {
        return {ProbeState::transport_error, {}, std::nullopt, "unable to open SNMP session"};
    }

    const auto close_handle = [&] { snmp_sess_close(handle); };
    netsnmp_pdu* request_pdu = snmp_pdu_create(SNMP_MSG_GET);
    PendingResponse pending{};
    std::size_t response_index = 0;
    for (const auto& text : {request.measurement_oids[0], request.measurement_oids[1], request.uptime_oid}) {
        oid parsed[MAX_OID_LEN]{};
        std::size_t parsed_length = MAX_OID_LEN;
        if (!parse_oid(text, parsed, &parsed_length)) {
            snmp_free_pdu(request_pdu);
            close_handle();
            return {ProbeState::protocol_error, {}, std::nullopt, "invalid numeric OID"};
        }
        pending.expected_oids[response_index++].assign(parsed, parsed + parsed_length);
        snmp_add_null_var(request_pdu, parsed, parsed_length);
    }

    if (snmp_sess_async_send(handle, request_pdu, response_callback, &pending) == 0) {
        snmp_free_pdu(request_pdu);
        close_handle();
        return {ProbeState::transport_error, {}, std::nullopt, "unable to send SNMP request"};
    }

    while (!pending.complete) {
        if (cancellation_requested.load()) {
            close_handle();
            return {ProbeState::cancelled, {}, std::nullopt, "cancelled while awaiting SNMP response"};
        }

        int max_fd = 0;
        fd_set read_fds;
        FD_ZERO(&read_fds);
        timeval timeout{};
        int block = 0;
        snmp_sess_select_info(handle, &max_fd, &read_fds, &timeout, &block);

        constexpr auto cancellation_poll = std::chrono::milliseconds(50);
        const auto cancellation_wait = std::chrono::duration_cast<std::chrono::microseconds>(cancellation_poll);
        const auto library_wait = block ? cancellation_wait :
            std::chrono::seconds(timeout.tv_sec) + std::chrono::microseconds(timeout.tv_usec);
        const auto wait = std::min(library_wait, cancellation_wait);
        timeval selected_timeout{static_cast<decltype(timeval{}.tv_sec)>(std::chrono::duration_cast<std::chrono::seconds>(wait).count()),
                                 static_cast<decltype(timeval{}.tv_usec)>(wait.count() % 1'000'000)};
        const int ready = select(max_fd, &read_fds, nullptr, nullptr, &selected_timeout);
        if (ready > 0) {
            snmp_sess_read(handle, &read_fds);
        } else if (ready == 0) {
            snmp_sess_timeout(handle);
        } else {
            close_handle();
            return {ProbeState::transport_error, {}, std::nullopt, "select failed while awaiting SNMP response"};
        }
    }

    close_handle();
    return pending.result;
}

} // namespace stg::feasibility
