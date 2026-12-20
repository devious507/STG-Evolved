// SPDX-License-Identifier: GPL-3.0-or-later
#define STG_WINDOW_TEST
#include "../src/window.cpp"
#include <QProcess>
#include <QtTest/QTest>
#include <thread>

class WindowTest : public QObject {
    Q_OBJECT
    stg::feasibility::SocketRuntime sockets;
    static void configure(Window& w) {
        w.host->setText("127.0.0.1:1161"); w.community->setText("public");
        w.oid1->setText("1.3.6.1.2.1.2.2.1.10.1");
        w.oid2->setText("1.3.6.1.2.1.2.2.1.16.1"); w.interval->setValue(100);
    }
private slots:
    void initTestCase() { QVERIFY(sockets.ready()); }
    void commandLineOptions() {
        const auto defaults = parseStartup({"stg_evolved"}); QVERIFY(defaults.ok); QCOMPARE(defaults.version, QString("2c")); QVERIFY(!defaults.probe);
        const auto shortOptions = parseStartup({"stg_evolved", "-v", "1", "-c", "example", "--probe", "10.1.1.1"});
        QVERIFY(shortOptions.ok); QVERIFY(shortOptions.probe); QCOMPARE(shortOptions.host, QString("10.1.1.1")); QCOMPARE(shortOptions.community, QString("example")); QCOMPARE(shortOptions.version, QString("1"));
        const auto longOptions = parseStartup({"stg_evolved", "--host", "router", "--community", "example"});
        QVERIFY(longOptions.ok); QCOMPARE(longOptions.host, QString("router")); QVERIFY(!longOptions.probe);
        QVERIFY(parseStartup({"stg_evolved", "-h"}).help);
        QVERIFY(!parseStartup({"stg_evolved", "--probe", "router"}).ok);
        QVERIFY(!parseStartup({"stg_evolved", "--probe", "-c", "example"}).ok);
        QVERIFY(!parseStartup({"stg_evolved", "--host", ""}).ok);
        QVERIFY(!parseStartup({"stg_evolved", "-c", ""}).ok);
        QVERIFY(!parseStartup({"stg_evolved", "--host", "a", "b"}).ok);
        QVERIFY(!parseStartup({"stg_evolved", "-v", "3"}).ok);
        QVERIFY(!parseStartup({"stg_evolved", "-c", "--probe", "router"}).ok);
        QVERIFY(!parseStartup({"stg_evolved", "--host", "--probe"}).ok);
        QVERIFY(!parseStartup({"stg_evolved", "-v", "--probe"}).ok);
        const auto literal = parseStartup({"stg_evolved", "--community=--probe", "router"});
        QVERIFY(literal.ok); QCOMPARE(literal.community, QString("--probe")); QVERIFY(!literal.probe);
        const auto indexed = parseStartup({"stg_evolved", "-c", "example", "--probe", "5", "10.1.1.1"});
        QVERIFY(indexed.ok); QVERIFY(indexed.probeIndex); QCOMPARE(*indexed.probeIndex, std::uint32_t(5)); QCOMPARE(indexed.host, QString("10.1.1.1"));
        QVERIFY(!parseStartup({"stg_evolved", "-c", "example", "--probe", "0", "router"}).ok);
        QVERIFY(!parseStartup({"stg_evolved", "-c", "example", "--probe=2147483648", "router"}).ok);
        const auto error = parseStartup({"stg_evolved", "-c", "fixture-secret", "--bad"});
        QVERIFY(!error.ok); QVERIFY(!error.error.contains("fixture-secret"));
    }
    void indexedProbeSelectsAndStarts() {
        Window w; std::atomic_int monitors{0};
        w.discoveryProbe = [](const ProbeRequest&, const std::atomic_bool&) { return DiscoveryResult{ProbeState::ok, {{5, "Gi5", "", {}, false}}, {}}; };
        w.detailProbe = [](const ProbeRequest&, InterfaceInfo entry, const std::atomic_bool&) { entry.high_capacity = true; entry.maximum_bytes_per_second = 125000000.0; return DiscoveryResult{ProbeState::ok, {entry}, {}}; };
        w.probe = [&](const ProbeRequest&, const std::atomic_bool& token) { ++monitors; while (!token.load()) std::this_thread::sleep_for(std::chrono::milliseconds(5)); return ProbeResult{ProbeState::cancelled, {}, {}, {}}; };
        w.applyStartup(parseStartup({"stg_evolved", "-c", "example", "--probe", "5", "10.1.1.1"}));
        QTRY_VERIFY_WITH_TIMEOUT(w.active && monitors.load() == 1, 2000);
        QCOMPARE(w.request.measurement_oids[0], std::string("1.3.6.1.2.1.31.1.1.1.6.5"));
        QCOMPARE(w.request.measurement_oids[1], std::string("1.3.6.1.2.1.31.1.1.1.10.5"));
        QCOMPARE(w.credibleRate[0]->text(), QString("125000000")); QCOMPARE(w.credibleRate[1]->text(), QString("125000000"));
        w.stop->click(); QTRY_VERIFY_WITH_TIMEOUT(!w.pending, 1000);
    }
    void indexedProbeMissingInterfaceDoesNotStart() {
        Window w;
        w.discoveryProbe = [](const ProbeRequest&, const std::atomic_bool&) { return DiscoveryResult{ProbeState::ok, {{8, "Gi8", "", {}, false}}, {}}; };
        w.applyStartup(parseStartup({"stg_evolved", "-c", "example", "--probe", "5", "router"}));
        QTRY_VERIFY_WITH_TIMEOUT(w.discoveryStatus->text().contains("not found"), 2000);
        QVERIFY(!w.active); QVERIFY(!w.detailPending);
    }
    void indexedProbeManualEditCancelsPendingDetail() {
        Window w;
        w.discoveryProbe = [](const ProbeRequest&, const std::atomic_bool&) { return DiscoveryResult{ProbeState::ok, {{5, "Gi5", "", {}, false}}, {}}; };
        w.detailProbe = [](const ProbeRequest&, InterfaceInfo entry, const std::atomic_bool&) { std::this_thread::sleep_for(std::chrono::milliseconds(100)); entry.high_capacity = true; return DiscoveryResult{ProbeState::ok, {entry}, {}}; };
        w.applyStartup(parseStartup({"stg_evolved", "-c", "example", "--probe", "5", "router"}));
        QTRY_VERIFY_WITH_TIMEOUT(w.detailPending, 2000);
        w.oid1->setText("manual"); w.oid1->textEdited("manual");
        QTRY_VERIFY_WITH_TIMEOUT(!w.detailPending, 2000);
        QCOMPARE(w.oid1->text(), QString("manual")); QVERIFY(!w.active);
    }
    void indexedProbeSwapDuringDiscoveryPreventsAutoStart() {
        Window w;
        w.discoveryProbe = [](const ProbeRequest&, const std::atomic_bool&) { std::this_thread::sleep_for(std::chrono::milliseconds(100)); return DiscoveryResult{ProbeState::ok, {{5, "Gi5", "", {}, false}}, {}}; };
        w.applyStartup(parseStartup({"stg_evolved", "-c", "example", "--probe", "5", "router"}));
        QTRY_VERIFY_WITH_TIMEOUT(w.discoveryWatcher.isRunning(), 1000);
        const auto green = w.oid1->text(), blue = w.oid2->text(); w.swapOids->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.interfaces->count() == 2, 2000);
        QCOMPARE(w.oid1->text(), blue); QCOMPARE(w.oid2->text(), green); QVERIFY(!w.active); QVERIFY(!w.detailPending);
    }
    void commandLineStartsDiscoveryOnce() {
        Window w; std::atomic_int calls{0};
        w.discoveryProbe = [&](const ProbeRequest& request, const std::atomic_bool&) {
            ++calls; if (request.target != "10.1.1.1" || request.community != "example" || request.version != SnmpVersion::v1) return DiscoveryResult{ProbeState::protocol_error, {}, "wrong input"};
            return DiscoveryResult{ProbeState::ok, {}, {}};
        };
        auto options = parseStartup({"stg_evolved", "-v", "1", "-c", "example", "--probe", "10.1.1.1"});
        w.show(); w.applyStartup(options); QTRY_COMPARE_WITH_TIMEOUT(calls.load(), 1, 2000);
        QTRY_VERIFY_WITH_TIMEOUT(!w.discoveryWatcher.isRunning(), 2000);
        QCOMPARE(w.host->text(), QString("10.1.1.1")); QCOMPARE(w.version->currentIndex(), 1);
        QVERIFY(!w.active); QCOMPARE(calls.load(), 1);
    }
    void timingControlsAlignAndFitBounds() {
        Window w; w.show(); QCoreApplication::processEvents();
        QLabel *blue = nullptr, *timeoutLabel = nullptr;
        for (auto* label : w.findChildren<QLabel*>()) { if (label->text() == "Blue counter OID") blue = label; if (label->text() == "Request timeout") timeoutLabel = label; }
        QVERIFY(blue); QVERIFY(timeoutLabel);
        QCOMPARE(blue->mapTo(&w, QPoint()).x(), timeoutLabel->mapTo(&w, QPoint()).x());
        QVERIFY(w.interval->width() <= w.interval->sizeHint().width()); QVERIFY(w.timeout->width() <= w.timeout->sizeHint().width());
        w.interval->setValue(2000000000); w.timeout->setValue(60000);
        QCOMPARE(w.interval->value(), 2000000000); QCOMPARE(w.timeout->value(), 60000);
    }
    void configurationUsesCompactPairedRows() {
        Window w; w.show(); QCoreApplication::processEvents(); w.resize(w.minimumSizeHint()); QCoreApplication::processEvents();
        const auto checkPair = [&](QWidget* left, QWidget* right) {
            QVERIFY(left->isVisible()); QVERIFY(right->isVisible());
            const QRect a(left->mapTo(&w, QPoint(0, 0)), left->size());
            const QRect b(right->mapTo(&w, QPoint(0, 0)), right->size());
            QVERIFY(a.center().y() >= b.top() && a.center().y() <= b.bottom());
            QVERIFY(a.right() < b.left()); QVERIFY(w.rect().contains(a)); QVERIFY(w.rect().contains(b));
        };
        checkPair(w.oid1, w.oid2); checkPair(w.credibleRate[0], w.credibleRate[1]);
        checkPair(w.interval, w.timeout); checkPair(w.swapOids, w.showAverage);
        for (const QString text : {"Green counter OID", "Blue counter OID", "Green max credible bytes/s", "Blue max credible bytes/s", "Poll interval", "Request timeout"}) {
            bool found = false;
            for (auto* label : w.findChildren<QLabel*>()) if (label->text() == text) {
                found = true; QVERIFY(label->isVisible()); QVERIFY(label->buddy());
                QVERIFY(w.rect().contains(QRect(label->mapTo(&w, QPoint(0, 0)), label->size())));
            }
            QVERIFY(found);
        }
    }
    void swapOidsPreservesOtherSettings() {
        Window w; QLineEdit original;
        QVERIFY(w.oid1->minimumWidth() >= qCeil(original.sizeHint().width() * 1.25));
        QVERIFY(w.oid2->minimumWidth() >= qCeil(original.sizeHint().width() * 1.25));
        w.oid1->setText("  custom green  "); w.oid2->setText("");
        w.credibleRate[0]->setText("123"); w.credibleRate[1]->setText("456");
        w.request.measurement_oids = {"running-green", "running-blue"};
        w.swapOids->click();
        QCOMPARE(w.oid1->text(), QString("")); QCOMPARE(w.oid2->text(), QString("  custom green  "));
        QCOMPARE(w.credibleRate[0]->text(), QString("456")); QCOMPARE(w.credibleRate[1]->text(), QString("123"));
        QCOMPARE(w.request.measurement_oids[0], std::string("running-green"));
        w.swapOids->click(); QCOMPARE(w.oid1->text(), QString("  custom green  ")); QCOMPARE(w.oid2->text(), QString(""));
    }
    void swapRestartsAfterPendingRequest() {
        Window w; configure(w); w.credibleRate[0]->setText("10"); w.credibleRate[1]->setText("100");
        std::atomic_int calls{0}; std::atomic_bool release{false};
        w.probe = [&](const ProbeRequest&, const std::atomic_bool& token) {
            ++calls; while (!token.load() && !release.load()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
            ProbeResult r; r.state = ProbeState::cancelled; return r;
        };
        w.start->click(); QTRY_COMPARE_WITH_TIMEOUT(calls.load(), 1, 1000);
        const int runningInterval = w.timer.interval(); w.interval->setValue(5000);
        const auto green = w.request.measurement_oids[0], blue = w.request.measurement_oids[1];
        w.swapOids->click(); QVERIFY(w.restartAfterSwap); QVERIFY(!w.swapOids->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(w.active && calls.load() >= 2, 2000);
        QCOMPARE(w.timer.interval(), runningInterval);
        QCOMPARE(w.request.measurement_oids[0], blue); QCOMPARE(w.request.measurement_oids[1], green);
        QCOMPARE(w.credibleRate[0]->text(), QString("100")); QCOMPARE(w.credibleRate[1]->text(), QString("10"));
        QVERIFY(w.graph->points.empty()); release.store(true); w.stop->click(); QTRY_VERIFY_WITH_TIMEOUT(!w.pending, 1000);
    }
    void stopCancelsPendingSwapRestart() {
        Window w; configure(w); std::atomic_bool finish{false}; std::atomic_int calls{0};
        w.probe = [&](const ProbeRequest&, const std::atomic_bool&) {
            ++calls; while (!finish.load()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
            ProbeResult r; r.state = ProbeState::ok; return r;
        };
        w.start->click(); QTRY_COMPARE_WITH_TIMEOUT(calls.load(), 1, 1000);
        w.swapOids->click(); QVERIFY(w.restartAfterSwap); w.stop->click(); finish = true;
        QTRY_VERIFY_WITH_TIMEOUT(!w.pending, 1000);
        QVERIFY(!w.active); QVERIFY(!w.restartAfterSwap); QCOMPARE(calls.load(), 1);
    }
    void swapCancelsPendingDetailWithoutOverwrite() {
        Window w; configure(w); w.discovered = {{42, "test", "", {}, true}}; w.interfaces->addItem("test");
        w.detailProbe = [](const ProbeRequest&, InterfaceInfo entry, const std::atomic_bool&) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            return DiscoveryResult{ProbeState::ok, {entry}, {}};
        };
        w.interfaces->setCurrentIndex(1); w.interfaces->activated(1);
        const auto green = w.oid1->text(), blue = w.oid2->text(); w.swapOids->click();
        QTRY_VERIFY_WITH_TIMEOUT(!w.detailPending, 2000);
        QCOMPARE(w.oid1->text(), blue); QCOMPARE(w.oid2->text(), green);
    }
    void interfaceSelectionUsesDiscoveryAndSpeed() {
        Window w; configure(w);
        w.discoveryProbe = [](const ProbeRequest&, const std::atomic_bool&) {
            return DiscoveryResult{ProbeState::ok, {{42, "Gi1", "uplink", 125000000.0, true}, {7, "Gi2", "", std::nullopt, false}}, {}};
        };
        w.detailProbe = [](const ProbeRequest&, InterfaceInfo entry, const std::atomic_bool&) { return DiscoveryResult{ProbeState::ok, {entry}, {}}; };
        w.discover->click(); QTRY_COMPARE_WITH_TIMEOUT(w.interfaces->count(), 3, 2000);
        QVERIFY(w.interfaces->itemText(1).contains("Gi1")); QVERIFY(w.interfaces->itemText(1).contains("uplink"));
        w.interfaces->setCurrentIndex(1);
        w.interfaces->activated(1);
        QTRY_COMPARE_WITH_TIMEOUT(w.oid1->text(), QString("1.3.6.1.2.1.31.1.1.1.6.42"), 2000);
        QCOMPARE(w.oid2->text(), QString("1.3.6.1.2.1.31.1.1.1.10.42"));
        QCOMPARE(w.credibleRate[0]->text(), QString("125000000"));
        w.interfaces->setCurrentIndex(2);
        w.interfaces->activated(2);
        QTRY_COMPARE_WITH_TIMEOUT(w.oid1->text(), QString("1.3.6.1.2.1.2.2.1.10.7"), 2000);
        QVERIFY(w.credibleRate[0]->text().isEmpty()); QVERIFY(w.credibleRate[1]->text().isEmpty());
        QVERIFY(w.discoveryStatus->text().contains("unknown"));
        w.host->setText("192.0.2.5");
        QCOMPARE(w.interfaces->count(), 1); QVERIFY(w.discovered.empty());
    }
    void interfaceSearchThresholdAndTyping() {
        for (int count : {49, 50}) {
            Window w; configure(w);
            w.discoveryProbe = [count](const ProbeRequest&, const std::atomic_bool&) {
                DiscoveryResult result; result.state = ProbeState::ok;
                for (int i = 1; i <= count; ++i) result.interfaces.push_back({static_cast<std::uint32_t>(i), "Gi" + std::to_string(i), "uplink", 1000.0, true});
                return result;
            };
            const auto original = w.oid1->text(); w.discover->click();
            QTRY_COMPARE_WITH_TIMEOUT(w.interfaces->count(), count + 1, 2000);
            QCOMPARE(w.interfaces->isEditable(), count >= 50);
            QCOMPARE(w.interfaces->minimumContentsLength(), 45);
            QVERIFY(w.interfaces->sizeHint().width() > w.fontMetrics().horizontalAdvance("Select an interface") * 2);
            QVERIFY(w.interfaces->view()->minimumWidth() >= w.interfaces->sizeHint().width());
            if (count >= 50) {
                QCOMPARE(w.interfaces->completer()->filterMode(), Qt::MatchContains);
                QCOMPARE(w.interfaces->completer()->caseSensitivity(), Qt::CaseInsensitive);
                w.interfaces->setEditText("uplink"); QCOMPARE(w.oid1->text(), original);
            }
        }
    }
    void discoveryDiscardsResultsAfterIdentityChanges() {
        Window w; configure(w);
        w.discoveryProbe = [](const ProbeRequest&, const std::atomic_bool&) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            return DiscoveryResult{ProbeState::ok, {{42, "Gi1", "", 125000000.0, true}}, {}};
        };
        w.discover->click(); w.host->setText("192.0.2.5");
        QTRY_VERIFY_WITH_TIMEOUT(!w.discoveryWatcher.isRunning(), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(w.discoveryStatus->text().contains("discarded"), 2000);
        QCOMPARE(w.interfaces->count(), 1); QVERIFY(w.discovered.empty());
    }
    void discoveryCanBeCancelledWithoutChangingSettings() {
        Window w; configure(w); const auto original = w.oid1->text();
        w.discoveryProbe = [](const ProbeRequest&, const std::atomic_bool& cancelled) {
            while (!cancelled.load()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
            return DiscoveryResult{ProbeState::cancelled, {}, "Discovery cancelled"};
        };
        w.discover->click(); QVERIFY(w.cancelDiscovery->isEnabled()); w.cancelDiscovery->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.discoveryStatus->text().contains("cancelled"), 2000);
        QCOMPARE(w.oid1->text(), original); QVERIFY(w.discover->isEnabled());
    }
    void discoveryReportsSanitizedFailure() {
        Window w; configure(w);
        w.discoveryProbe = [](const ProbeRequest&, const std::atomic_bool&) { return DiscoveryResult{ProbeState::timeout, {}, "Discovery exceeded its 30-second limit"}; };
        w.discover->click(); QTRY_VERIFY_WITH_TIMEOUT(w.discoveryStatus->text().contains("30-second"), 2000);
        QVERIFY(!w.discoveryStatus->text().contains("public"));
    }
    void cancelledCompletedDetailDoesNotOverwrite() {
        Window w; configure(w); w.discovered = {{42, "test", "", {}, true}}; w.interfaces->addItem("test");
        w.detailProbe = [](const ProbeRequest&, InterfaceInfo entry, const std::atomic_bool&) { return DiscoveryResult{ProbeState::ok, {entry}, {}}; };
        const auto before = w.oid1->text(); w.interfaces->setCurrentIndex(1); w.interfaces->activated(1);
        w.detailWatcher.waitForFinished(); w.cancelDiscovery->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.discoveryStatus->text().contains("cancelled"), 2000);
        QCOMPARE(w.oid1->text(), before);
    }
    void detailDiscardsChangedSelection() {
        Window w; configure(w);
        w.discovered = {{1, "one", "", {}, true}, {2, "two", "", {}, true}};
        w.interfaces->addItems({"one", "two"});
        w.detailProbe = [](const ProbeRequest&, InterfaceInfo entry, const std::atomic_bool&) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100)); return DiscoveryResult{ProbeState::ok, {entry}, {}};
        };
        const auto original = w.oid1->text();
        w.interfaces->setCurrentIndex(1); w.interfaces->activated(1);
        w.interfaces->setCurrentIndex(2);
        QTRY_VERIFY_WITH_TIMEOUT(w.discoveryStatus->text().contains("discarded"), 2000);
        QCOMPARE(w.oid1->text(), original);
    }
    void discoverySpeedFallback() {
        QCOMPARE(*interfaceSpeed(1000, 100000000), 125000000.0);
        QCOMPARE(*interfaceSpeed(0, 100000000), 12500000.0);
        QVERIFY(!interfaceSpeed(0, UINT32_MAX));
        QVERIFY(!interfaceSpeed(std::nullopt, std::nullopt));
    }
    void discoveryUsesLocalSimulator() {
        if (QStringLiteral(STG_SNMPD_EXECUTABLE).isEmpty()) QSKIP("snmpd is not available");
        QProcess agent; agent.start(STG_SNMPD_EXECUTABLE, {"-f", "-Lo", "-C", "-c", STG_SNMPD_CONFIG});
        QVERIFY2(agent.waitForStarted(3000), qPrintable(agent.errorString())); QTest::qWait(100);
        ProbeRequest request; request.target = "127.0.0.1:1161"; request.community = "public"; request.timeout_ms = 1000;
        std::atomic_bool cancelled{false};
        auto response = discoverInterfaces(request, cancelled);
        QCOMPARE(response.state, ProbeState::ok);
        for (const auto& entry : response.interfaces) QVERIFY(entry.index > 0);
        cancelled.store(true);
        QCOMPARE(discoverInterfaces(request, cancelled).state, ProbeState::cancelled);
        agent.terminate(); QVERIFY(agent.waitForFinished(3000));
    }
    void configurationPanelFollowsControlPalette() {
        Window w;
        QPalette colors = w.palette();
        colors.setColor(QPalette::Active, QPalette::Window, QColor("#182430"));
        colors.setColor(QPalette::Active, QPalette::WindowText, QColor("#f1f3f5"));
        const auto inputBase = w.host->palette().color(QPalette::Active, QPalette::Base);
        const auto inputText = w.host->palette().color(QPalette::Active, QPalette::Text);
        w.setPalette(colors); QCoreApplication::processEvents();
        QVERIFY(w.configuration->autoFillBackground());
        QCOMPARE(w.configuration->palette().color(QPalette::Active, QPalette::Window), QColor("#182430").lighter(120));
        QCOMPARE(w.configuration->palette().color(QPalette::Active, QPalette::WindowText), QColor("#f1f3f5"));
        QCOMPARE(w.host->palette().color(QPalette::Active, QPalette::Base), inputBase);
        QCOMPARE(w.host->palette().color(QPalette::Active, QPalette::Text), inputText);
    }
    void configurationPanelUpdatesAfterThemeChange() {
        Window w; w.show();
        QPalette colors = w.palette();
        colors.setColor(QPalette::Active, QPalette::Window, QColor("#263442"));
        colors.setColor(QPalette::Active, QPalette::WindowText, QColor("#eef3f7"));
        w.setPalette(colors); QCoreApplication::processEvents();
        QCOMPARE(w.configuration->palette().color(QPalette::Active, QPalette::Window), QColor("#263442").lighter(120));
        QCOMPARE(w.configuration->palette().color(QPalette::Active, QPalette::WindowText), QColor("#eef3f7"));
    }
    void configurationPanelRendersDifferentFromWindow() {
        for (const QColor base : {QColor("#ffffff"), QColor("#202020"), QColor("#000000")}) {
            Window w; QPalette colors = w.palette();
            colors.setColor(QPalette::Window, base);
            colors.setColor(QPalette::WindowText, base.lightness() > 128 ? Qt::black : Qt::white);
            w.setPalette(colors); w.show(); QCoreApplication::processEvents();
            QImage image(w.configuration->size(), QImage::Format_ARGB32);
            image.fill(Qt::transparent); w.configuration->render(&image);
            QCOMPARE(image.pixelColor(2, 2).rgba(), w.configuration->palette().color(QPalette::Window).rgba());
            QVERIFY(image.pixelColor(2, 2) != base);
            QCOMPARE(w.configuration->palette().color(QPalette::WindowText), colors.color(QPalette::WindowText));
        }
    }
    void readableRateUnits() {
        QCOMPARE(formatRate(0), QString("0 B/s"));
        QCOMPARE(formatRate(850), QString("850 B/s"));
        QCOMPARE(formatRate(999.99), QString("1 kB/s"));
        QCOMPARE(formatRate(1000), QString("1 kB/s"));
        QCOMPARE(formatRate(12400), QString("12.4 kB/s"));
        QCOMPARE(formatRate(125000000), QString("125 MB/s"));
        QCOMPARE(formatRate(1200000000), QString("1.2 GB/s"));
        QCOMPARE(formatRate(0.0001), QString("<0.001 B/s"));
        QCOMPARE(formatRate(1000000, true), QString("8 Mb/s"));
        QCOMPARE(QString(rateUnit(500000000, true).label), QString("Mb/s"));
    }
    void defaultOidsAreEditable() {
        Window w;
        QCOMPARE(w.oid1->text(), QString("1.3.6.1.2.1.31.1.1.1.6.1"));
        QCOMPARE(w.oid2->text(), QString("1.3.6.1.2.1.31.1.1.1.10.1"));
        w.oid1->setText("1.3.6.1.2.1.2.2.1.10.42");
        w.oid2->setText("1.3.6.1.2.1.2.2.1.16.42");
        QCOMPARE(w.oid1->text(), QString("1.3.6.1.2.1.2.2.1.10.42"));
        QCOMPARE(w.oid2->text(), QString("1.3.6.1.2.1.2.2.1.16.42"));
    }
    void rejectsInvalidCredibleRate() {
        Window w; configure(w); w.credibleRate[0]->setText("-1"); w.start->click();
        QVERIFY(!w.active); QVERIFY(w.status->text().contains("positive"));
    }
    void sessionUsesEachSeriesCredibleRate() {
        Window w; configure(w); w.credibleRate[0]->setText("10"); w.credibleRate[1]->setText("100");
        w.probe = [](const ProbeRequest&, const std::atomic_bool& token) {
            while (!token.load()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
            ProbeResult r; r.state = ProbeState::cancelled; return r;
        };
        w.start->click(); QVERIFY(w.active);
        auto r = [](std::uint32_t a, std::uint32_t b, std::uint32_t uptime) {
            ProbeResult p; p.state = ProbeState::ok; p.counters = {CounterValue{a, false}, CounterValue{b, false}}; p.uptime_ticks = uptime; return p;
        };
        w.engine.accept(r(4294967290U, 4294967290U, 100), 1000);
        auto valid = w.engine.accept(r(4, 54, 200), 2000);
        QCOMPARE(valid.state, RateSample::State::valid); QCOMPARE(valid.bytes_per_second[0], 10.0); QCOMPARE(valid.bytes_per_second[1], 60.0);
        w.stop->click(); QTRY_VERIFY_WITH_TIMEOUT(!w.pending, 1000);
    }
    void slowRequestDoesNotOverlapAndStopDiscardsResult() {
        Window w; configure(w); std::atomic_int calls{0}; std::atomic_bool cancelled{false};
        w.probe = [&](const ProbeRequest&, const std::atomic_bool& token) {
            ++calls; while (!token.load()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
            cancelled = true; ProbeResult r; r.state = ProbeState::ok; return r;
        };
        w.start->click(); QTRY_VERIFY_WITH_TIMEOUT(calls.load() == 1, 1000);
        QTRY_VERIFY_WITH_TIMEOUT(w.graph->points.size() >= 1, 1000);
        QCOMPARE(calls.load(), 1); QCOMPARE(w.graph->points.back().sample.state, RateSample::State::invalid);
        w.stop->click(); QTRY_VERIFY_WITH_TIMEOUT(cancelled.load(), 1000);
        QTRY_VERIFY_WITH_TIMEOUT(!w.pending, 1000);
        QCOMPARE(w.status->text(), QString("Stopped"));
        QCOMPARE(w.current[0]->text(), QString("—"));
        QCOMPARE(calls.load(), 1);
    }
    void graphAgesAndDisplaysIsolatedPoints() {
        Graph graph; graph.resize(800, 300);
        RateSample valid{RateSample::State::valid, {20, 10}};
        graph.append(0, valid); graph.append(400000, {}); graph.append(800000, valid);
        QImage img(graph.size(), QImage::Format_ARGB32); img.fill(Qt::transparent); graph.render(&img);
        bool green = false; for (int y = 0; y < img.height(); ++y) for (int x = 0; x < img.width(); ++x)
            if (img.pixelColor(x,y) == QColor("#168b48")) green = true;
        QVERIFY(green); QCOMPARE(graph.points.size(), std::size_t(3));
        // A bridged horizontal green line would cross the midpoint between samples.
        const QRectF plot = graph.rect().adjusted(65, 15, -15, -35);
        const int middleX = qRound(plot.right() - 400000.0 * plot.width() / 900000.0);
        int greenNearMidpoint = 0;
        for (int y = 20; y < img.height() - 40; ++y) for (int x = middleX - 3; x <= middleX + 3; ++x)
            if (img.pixelColor(x,y) == QColor("#168b48")) ++greenNearMidpoint;
        QCOMPARE(greenNearMidpoint, 0);
        graph.advance(1300001); QCOMPARE(graph.points.size(), std::size_t(1));
    }
    void barsAreLayeredGreenThenBlue() {
        Graph graph; graph.resize(800, 300);
        RateSample first{RateSample::State::valid, {20, 10}};
        graph.append(0, first); graph.append(400000, first); graph.append(800000, first);
        QImage img(graph.size(), QImage::Format_ARGB32); img.fill(Qt::transparent); graph.render(&img);
        const QRectF plot = graph.rect().adjusted(65, 15, -15, -35);
        const int x = qRound(plot.right() - 400000.0 * plot.width() / 900000.0);
        QCOMPARE(img.pixelColor(x, qRound(graph.plotY(5, plot, graph.axisScale()))), QColor("#2766b0"));
        QCOMPARE(img.pixelColor(x, qRound(graph.plotY(15, plot, graph.axisScale()))), QColor("#168b48"));
    }
    void alternatingWarningDetection() {
        for (bool reverse : {false, true}) {
            AlternationDetector detector;
            for (int i = 0; i < 6; ++i) {
                const double value = ((i % 2) == (reverse ? 0 : 1)) ? 800000000.0 : 10000.0;
                const bool warning = detector.add({RateSample::State::valid, {value, 0}});
                QCOMPARE(warning, i == 5);
            }
            QVERIFY(!detector.add({}));
            for (int i = 0; i < 6; ++i) QVERIFY(!detector.add({RateSample::State::valid, {0, 0}}));
            for (int i = 0; i < 6; ++i) { const bool found = detector.add({RateSample::State::valid, {0, i % 2 ? 2000000.0 : 0.0}}); if (i == 5) QVERIFY(found); }
            for (int i = 0; i < 6; ++i) detector.add({RateSample::State::valid, {2000000.0, 2000000.0}});
            QVERIFY(!detector.add({RateSample::State::valid, {2000000.0, 2000000.0}}));
        }
        Window w; QCOMPARE(w.interval->value(), 2000);
    }
    void monitoringShowsAndClearsAlternationWarning() {
        Window w; configure(w); std::atomic_int calls{0};
        w.probe = [&](const ProbeRequest&, const std::atomic_bool&) {
            const int n = ++calls; ProbeResult r;
            if (n >= 8) { r.state = ProbeState::timeout; return r; }
            r.state = ProbeState::ok;
            const std::uint64_t counter = static_cast<std::uint64_t>(n / 2) * 100000000ULL;
            r.counters = {CounterValue{counter, true}, CounterValue{counter, true}};
            return r;
        };
        w.start->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.alternationWarning->text().contains("Alternating rates"), 3000);
        QCOMPARE(w.timer.interval(), 100); QVERIFY(w.active);
        QTRY_VERIFY_WITH_TIMEOUT(calls.load() >= 8 && w.alternationWarning->text().isEmpty(), 3000);
        w.stop->click(); QTRY_VERIFY_WITH_TIMEOUT(!w.pending, 1000);
    }
    void redAverageHistoryAndScale() {
        Graph graph; graph.resize(800, 300);
        for (int i = 0; i < 9; ++i) graph.append(0, {RateSample::State::valid, {100, 0}});
        graph.append(1000, {RateSample::State::valid, {0, 0}});
        QCOMPARE(*graph.points.back().greenAverage, 90.0);
        graph.append(2000, {}); QVERIFY(!graph.points.back().greenAverage);
        graph.append(3000, {RateSample::State::valid, {0, 0}});
        QVERIFY(std::abs(*graph.points.back().greenAverage - 900.0 / 11.0) < 1e-9);
        graph.advance(900001); QCOMPARE(graph.points.size(), std::size_t(3));
        QVERIFY(std::abs(*graph.points.back().greenAverage - 900.0 / 11.0) < 1e-9);
        QCOMPARE(*graph.points.front().greenAverage, 90.0);
        QCOMPARE(graph.axisScale(), 100.0);
        graph.showGreenAverage = false; QCOMPARE(graph.axisScale(), 1.0);
        graph.showGreenAverage = true; graph.bits = true; QCOMPARE(graph.axisScale(), 1000.0);
        graph.points.clear(); QVERIFY(graph.points.empty());
    }
    void redLineOverlaysAndBreaksOnInvalid() {
        Graph graph; graph.resize(800, 300);
        RateSample valid{RateSample::State::valid, {10, 0}};
        for (int i = 0; i < 9; ++i) graph.append(0, valid);
        graph.append(200000, valid); graph.append(400000, {});
        graph.append(600000, valid); graph.append(800000, valid);
        QImage img(graph.size(), QImage::Format_ARGB32); img.fill(Qt::transparent); graph.render(&img);
        const QRectF plot = graph.rect().adjusted(65, 15, -15, -35);
        const int y = qRound(graph.plotY(10, plot, graph.axisScale()));
        const int connectedX = qRound(plot.right() - 100000.0 * plot.width() / 900000.0);
        const int gapX = qRound(plot.right() - 400000.0 * plot.width() / 900000.0);
        QCOMPARE(img.pixelColor(connectedX, y), QColor("#d22b2b"));
        QVERIFY(img.pixelColor(gapX, y) != QColor("#d22b2b"));
    }
    void redAverageRequiresTenValidSamplesAndTogglePreservesHistory() {
        Window w; QVERIFY(w.showAverage->isChecked());
        for (int i = 0; i < 9; ++i) w.graph->append(i * 1000, {RateSample::State::valid, {0, 0}});
        QVERIFY(!w.graph->points.back().greenAverage);
        w.graph->append(9000, {}); QVERIFY(!w.graph->points.back().greenAverage);
        w.graph->append(10000, {RateSample::State::valid, {100, 0}});
        QCOMPARE(*w.graph->points.back().greenAverage, 10.0);
        w.active = true; w.updateStats(); const QString averageText = w.average[0]->text();
        w.showAverage->setChecked(false); QVERIFY(!w.graph->showGreenAverage); QVERIFY(w.active);
        QCOMPARE(w.average[0]->text(), averageText);
        w.graph->append(11000, {RateSample::State::valid, {10, 0}});
        QVERIFY(w.graph->points.back().greenAverage.has_value());
        w.showAverage->setChecked(true); QVERIFY(w.graph->showGreenAverage);
        w.graph->advance(920001); w.graph->append(920001, {RateSample::State::valid, {10, 0}});
        QVERIFY(!w.graph->points.back().greenAverage);
        w.graph->points.clear(); w.graph->append(0, {RateSample::State::valid, {10, 0}});
        QVERIFY(!w.graph->points.back().greenAverage);
    }
    void averageCheckboxControlsRenderedLine() {
        Window w; w.show(); QCoreApplication::processEvents();
        for (int i = 0; i < 9; ++i) w.graph->append(0, {RateSample::State::valid, {10, 0}});
        w.graph->append(200000, {RateSample::State::valid, {10, 0}});
        w.graph->append(800000, {RateSample::State::valid, {10, 0}});
        const QRectF plot = w.graph->rect().adjusted(65, 15, -15, -35);
        const int x = qRound(plot.right() - 300000.0 * plot.width() / 900000.0);
        const int y = qRound(w.graph->plotY(10, plot, w.graph->axisScale()));
        auto redPixels = [&] { QImage image(w.graph->size(), QImage::Format_ARGB32); image.fill(Qt::transparent); w.graph->render(&image); int count = 0; for (int dy = -3; dy <= 3; ++dy) for (int dx = -3; dx <= 3; ++dx) if (image.pixelColor(x + dx, y + dy) == QColor("#d22b2b")) ++count; return count; };
        QVERIFY(redPixels() > 0);
        w.showAverage->setChecked(false); QCOMPARE(redPixels(), 0);
        w.showAverage->setChecked(true); QVERIFY(redPixels() > 0);
    }
    void localSimulatorProducesLiveValues() {
        if (QStringLiteral(STG_SNMPD_EXECUTABLE).isEmpty()) QSKIP("snmpd is not available");
        QProcess agent; agent.start(STG_SNMPD_EXECUTABLE, {"-f", "-Lo", "-C", "-c", STG_SNMPD_CONFIG});
        QVERIFY2(agent.waitForStarted(3000), qPrintable(agent.errorString())); QTest::qWait(100);
        Window w; configure(w); w.show(); w.start->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.current[0]->text().contains("b/s"), 5000);
        QVERIFY(!w.graph->points.empty()); w.stop->click();
        QTRY_VERIFY_WITH_TIMEOUT(!w.pending, 1000);
        agent.terminate(); QVERIFY(agent.waitForFinished(3000));
    }
    void tableUnitsMaximaAndExpiry() {
        Window w; w.units->setCurrentIndex(0); w.active = true;
        w.graph->append(0, {RateSample::State::valid, {1000000, 0}});
        w.graph->append(1000, {RateSample::State::valid, {500000, 2000000}});
        w.updateStats();
        QCOMPARE(w.current[0]->text(), QString("500 kB/s"));
        QCOMPARE(w.current[1]->text(), QString("2 MB/s"));
        QCOMPARE(w.maximum[0]->text(), QString("1 MB/s"));
        QCOMPARE(w.maximum[1]->text(), QString("2 MB/s"));
        QVERIFY(w.current[0]->alignment() & Qt::AlignRight);
        w.units->setCurrentIndex(1);
        QCOMPARE(w.current[0]->text(), QString("4 Mb/s"));
        QCOMPARE(w.maximum[0]->text(), QString("8 Mb/s"));
        QVERIFY(w.active); QCOMPARE(w.graph->points.size(), std::size_t(2)); QVERIFY(w.graph->bits);
        w.graph->append(2000, {}); w.updateStats();
        QCOMPARE(w.current[0]->text(), QString("—"));
        QCOMPARE(w.maximum[1]->text(), QString("16 Mb/s"));
        w.graph->advance(901001); w.updateStats();
        QCOMPARE(w.maximum[0]->text(), QString("—"));
        w.graph->append(901001, {RateSample::State::valid, {0, 0}}); w.updateStats();
        QCOMPARE(w.maximum[0]->text(), QString("0 b/s"));
        QCOMPARE(w.minimum[0]->text(), QString("—"));
    }
    void minimumExcludesZerosInvalidAndExpired() {
        Window w; w.active = true;
        w.graph->append(0, {RateSample::State::valid, {2, 0}});
        w.graph->append(1000, {RateSample::State::valid, {0, 5}});
        w.graph->append(2000, {});
        w.graph->append(3000, {RateSample::State::valid, {4, 3}});
        w.updateStats();
        QCOMPARE(w.minimum[0]->text(), QString("16 b/s"));
        QCOMPARE(w.minimum[1]->text(), QString("24 b/s"));
        w.graph->advance(900001); w.updateStats();
        QCOMPARE(w.minimum[0]->text(), QString("32 b/s"));
        w.graph->advance(903001); w.updateStats();
        QCOMPARE(w.minimum[0]->text(), QString("—"));
    }
    void averagesValidVisibleSamples() {
        Window w; w.active = true; w.units->setCurrentIndex(0);
        w.updateStats(); QCOMPARE(w.average[0]->text(), QString("—"));
        w.graph->append(0, {RateSample::State::valid, {0, 200}});
        w.graph->append(1000, {});
        w.graph->append(2000, {RateSample::State::valid, {100, 400}});
        w.updateStats(); QCOMPARE(w.average[0]->text(), QString("50 B/s")); QCOMPARE(w.average[1]->text(), QString("300 B/s"));
        QVERIFY(w.average[0]->alignment() & Qt::AlignRight);
        w.units->setCurrentIndex(1); QCOMPARE(w.average[0]->text(), QString("400 b/s")); QCOMPARE(w.average[1]->text(), QString("2.4 kb/s"));
        w.graph->advance(900001); w.updateStats(); QCOMPARE(w.average[0]->text(), QString("800 b/s"));
        w.active = false; w.updateStats(); QCOMPARE(w.average[0]->text(), QString("800 b/s"));
        w.graph->advance(902001); w.updateStats(); QCOMPARE(w.average[0]->text(), QString("—"));
    }
    void collapsePreservesSessionAndWindowSpace() {
        Window w; w.show(); QTest::qWait(100); configure(w);
        QVERIFY(w.disclosure->isChecked()); QVERIFY(w.configuration->isVisible());
        QCOMPARE(w.units->currentIndex(), 1); QVERIFY(w.graph->bits);
        QVERIFY(w.headers[0]->alignment() & Qt::AlignRight); QVERIFY(w.headers[1]->alignment() & Qt::AlignRight);
        const int expandedHeight = w.height(); w.active = true;
        w.disclosure->click(); QCoreApplication::processEvents();
        QVERIFY(!w.configuration->isVisible()); QVERIFY(w.height() < expandedHeight);
        QVERIFY(w.active); QVERIFY(w.start->isVisible()); QVERIFY(w.stop->isVisible()); QVERIFY(w.units->isVisible());
        w.disclosure->click(); QCoreApplication::processEvents();
        QVERIFY(w.configuration->isVisible()); QCOMPARE(w.height(), expandedHeight);
        QCOMPARE(w.host->text(), QString("127.0.0.1:1161")); QVERIFY(w.active);
    }
    void graphScaleAndPlotFollowUnitSelection() {
        Window w; w.units->setCurrentIndex(0); w.active = true; w.graph->resize(800, 300);
        w.graph->append(0, {RateSample::State::valid, {1000000, 500000}});
        w.updateStats();
        const QRectF plot = w.graph->rect().adjusted(65, 15, -15, -35);
        QCOMPARE(QString(w.graph->axisUnit().label), QString("MB/s"));
        QCOMPARE(w.graph->axisScale(), 2000000.0);
        QCOMPARE(w.graph->plotY(1000000, plot, w.graph->axisScale()), plot.bottom() - plot.height() / 2);
        QCOMPARE(w.current[0]->text(), QString("1 MB/s"));
        w.units->setCurrentIndex(1);
        QCOMPARE(QString(w.graph->axisUnit().label), QString("Mb/s"));
        QCOMPARE(w.graph->axisScale(), 10000000.0);
        QCOMPARE(w.graph->plotY(1000000, plot, w.graph->axisScale()), plot.bottom() - plot.height() * 0.8);
        QCOMPARE(w.current[0]->text(), QString("8 Mb/s"));
    }
};
QTEST_MAIN(WindowTest)
#include "test_window.moc"
