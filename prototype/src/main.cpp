// SPDX-License-Identifier: GPL-3.0-or-later
#include "stg/feasibility/socket_runtime.h"
#include <QCoreApplication>
#include <QTextStream>

#include "stg/feasibility/net_snmp_probe.h"

#include <atomic>

int main(int argc, char* argv[]) {
    stg::feasibility::SocketRuntime sockets;
    if (!sockets.ready()) { QTextStream(stderr) << "Unable to initialize network sockets.\n"; return 1; }
    QCoreApplication application(argc, argv);
    const auto arguments = application.arguments();
    if (arguments.size() == 3 && arguments[1] == "--probe") {
        std::atomic_bool cancelled{false};
        stg::feasibility::ProbeRequest request;
        request.target = arguments[2].toStdString();
        request.community = "public"; // Local simulator fixture only; never persisted or logged.
        request.measurement_oids = {
            "1.3.6.1.2.1.2.2.1.10.1",
            "1.3.6.1.2.1.2.2.1.16.1",
        };
        const auto result = stg::feasibility::NetSnmpProbe::get(request, cancelled);
        QTextStream(stdout) << "state=" << static_cast<int>(result.state)
                            << " uptime_ticks=" << (result.uptime_ticks ? QString::number(*result.uptime_ticks) : "none")
                            << " diagnostic=" << QString::fromStdString(result.diagnostic) << '\n';
        return result.state == stg::feasibility::ProbeState::ok ? 0 : 1;
    }

    QTextStream(stdout) << "STG Evolved feasibility probe: Qt Core linked successfully. Use --probe host:port for the local simulator.\n";
    return 0;
}
