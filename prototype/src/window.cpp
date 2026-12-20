// SPDX-License-Identifier: GPL-3.0-or-later
#include "stg/feasibility/rate_engine.h"
#include "stg/feasibility/interface_discovery.h"
#include "stg/feasibility/socket_runtime.h"
#include <QApplication>
#include <QAbstractItemView>
#include <QComboBox>
#include <QCheckBox>
#include <QCommandLineParser>
#include <QCompleter>
#include <QElapsedTimer>
#include <QEvent>
#include <QFormLayout>
#include <QGridLayout>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QTextStream>
#include <QToolButton>
#include <QVBoxLayout>
#ifdef Q_OS_MACOS
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#endif
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <deque>
#include <memory>
#include <functional>

using namespace stg::feasibility;
struct StartupOptions {
    bool ok = false, help = false, probe = false;
    QString host, community, version = "2c", error;
    std::optional<std::uint32_t> probeIndex;
};
static const char usage[] =
    "Usage: stg_evolved [OPTIONS] [HOST]\n\n"
    "STG Evolved — live SNMP interface traffic grapher\n\n"
    "Options:\n"
    "  -h, --help                  Show this help and exit\n"
    "  -c, --community COMMUNITY   SNMP community string\n"
    "  -v, --snmp-version VERSION  SNMP version: 1 or 2c (default: 2c)\n"
    "      --host HOST             Device hostname or IP address\n"
    "      --probe                 Discover interfaces on startup\n\n"
    "HOST may be supplied as a positional argument or with --host, but not both.\n"
    "--probe requires both a host and a community.\n\n"
    "Example:\n  stg_evolved -v 2c -c COMMUNITY --probe IP_ADDRESS\n";
static StartupOptions parseStartup(const QStringList& arguments) {
    QCommandLineParser parser;
    const QCommandLineOption help({"h", "help"}, "Help");
    const QCommandLineOption host("host", "Host", "HOST");
    const QCommandLineOption community({"c", "community"}, "Community", "COMMUNITY");
    const QCommandLineOption version({"v", "snmp-version"}, "SNMP version", "VERSION");
    const QCommandLineOption probe("probe", "Discover interfaces");
    parser.addOptions({help, host, community, version, probe});
    StartupOptions out;
    QStringList normalized = arguments;
    for (int i = 1; i < normalized.size(); ++i) {
        const QString arg = normalized[i];
        if (arg == "--") break;
        if (arg == "-c" || arg == "--community" || arg == "-v" || arg == "--snmp-version" || arg == "--host") { ++i; continue; }
        QString indexText;
        if (arg.startsWith("--probe=")) { indexText = arg.mid(8); normalized[i] = "--probe"; }
        else if (arg == "--probe" && i + 1 < normalized.size()) {
            const auto candidate = normalized[i + 1];
            if (!candidate.isEmpty() && std::all_of(candidate.begin(), candidate.end(), [](QChar c) { return c >= QChar('0') && c <= QChar('9'); })) { indexText = candidate; normalized.removeAt(i + 1); }
        }
        if (!indexText.isNull()) {
            bool ok = false; const auto index = indexText.toULongLong(&ok);
            if (!ok || index == 0 || index > 2147483647ULL || out.probeIndex) { out.error = "Interface index must be an integer from 1 to 2147483647."; return out; }
            out.probeIndex = static_cast<std::uint32_t>(index);
        }
    }
    for (int i = 1; i < arguments.size(); ++i) {
        const auto& arg = arguments[i];
        if (arg == "--") break;
        if (arg == "-c" || arg == "--community" || arg == "-v" || arg == "--snmp-version" || arg == "--host") {
            if (i + 1 >= arguments.size() || arguments[i + 1].startsWith('-')) {
                out.error = "An option is missing its value. Use --help for usage."; return out;
            }
            ++i;
        }
    }
    if (!parser.parse(normalized)) { out.error = "Invalid command-line options or missing option value. Use --help for usage."; return out; }
    if (parser.isSet(help)) { out.ok = true; out.help = true; return out; }
    const auto positional = parser.positionalArguments();
    if (positional.size() > 1 || (parser.isSet(host) && !positional.isEmpty())) { out.error = "Specify one host, either positionally or with --host."; return out; }
    out.host = parser.isSet(host) ? parser.value(host) : positional.value(0);
    out.community = parser.value(community); out.probe = parser.isSet(probe);
    if ((parser.isSet(host) && out.host.trimmed().isEmpty()) || (parser.isSet(community) && out.community.isEmpty())) { out.error = "Host and community values cannot be empty."; return out; }
    if (parser.isSet(version)) out.version = parser.value(version);
    if (out.version != "1" && out.version != "2c") { out.error = "SNMP version must be 1 or 2c."; return out; }
    if (out.probe && (out.host.trimmed().isEmpty() || out.community.isEmpty())) { out.error = "--probe requires both a host and a community."; return out; }
    out.ok = true; return out;
}
struct RateUnit { double divisor; const char* label; };
static RateUnit rateUnit(double value, bool bits = false) {
    if (value >= 1e9) return {1e9, bits ? "Gb/s" : "GB/s"};
    if (value >= 1e6) return {1e6, bits ? "Mb/s" : "MB/s"};
    if (value >= 1e3) return {1e3, bits ? "kb/s" : "kB/s"};
    return {1, bits ? "b/s" : "B/s"};
}
static QString rateNumber(double value) {
    if (value > 0 && value < 0.001) return "<0.001";
    QString result = QString::number(value, 'f', value < 1 ? 3 : value < 100 ? 2 : 1);
    if (result.contains('.')) { while (result.endsWith('0')) result.chop(1); if (result.endsWith('.')) result.chop(1); }
    return result;
}
static QString formatRate(double value, bool bits = false) {
    value *= bits ? 8 : 1;
    auto unit = rateUnit(value, bits);
    if (value / unit.divisor >= 999.95 && unit.divisor < 1e9) unit = rateUnit(unit.divisor * 1000, bits);
    return rateNumber(value / unit.divisor) + " " + unit.label;
}
class AlternationDetector {
    std::deque<std::array<double, 2>> values;
public:
    void reset() { values.clear(); }
    bool add(const RateSample& sample) {
        if (sample.state != RateSample::State::valid) { reset(); return false; }
        values.push_back(sample.bytes_per_second); if (values.size() > 6) values.pop_front();
        if (values.size() < 6) return false;
        for (std::size_t series = 0; series < 2; ++series) {
            bool alternating = true;
            for (std::size_t i = 1; i < values.size(); ++i) {
                const double left = values[i-1][series], right = values[i][series];
                const double high = std::max(left, right), low = std::min(left, right);
                if (high < 1000000.0 || high <= low || high < low * 10.0 ||
                    (i > 1 && ((values[i-2][series] < left) == (left < right)))) { alternating = false; break; }
            }
            if (alternating) return true;
        }
        return false;
    }
};
struct Point { qint64 time; RateSample sample; std::optional<double> greenAverage; };
class Graph : public QWidget {
public:
    std::deque<Point> points;
    qint64 now = 0;
    bool bits = false;
    bool showGreenAverage = true;
    Graph() { setMinimumSize(500, 250); }
    double axisScale() const {
        double maximum = 0;
        for (const auto& pt : points) if (pt.sample.state == RateSample::State::valid)
            { for (double v : pt.sample.bytes_per_second) maximum = std::max(maximum, v * (bits ? 8 : 1));
              if (showGreenAverage && pt.greenAverage) maximum = std::max(maximum, *pt.greenAverage * (bits ? 8 : 1)); }
        if (maximum <= 0) return 1;
        double n = std::pow(10.0, std::floor(std::log10(maximum * 1.1)));
        double x = maximum * 1.1 / n;
        return (x <= 1 ? 1 : x <= 2 ? 2 : x <= 5 ? 5 : 10) * n;
    }
    RateUnit axisUnit() const { return rateUnit(axisScale(), bits); }
    double plotY(double bytes, const QRectF& plot, double scale) const {
        return plot.bottom() - bytes * (bits ? 8 : 1) * plot.height() / scale;
    }
    void append(qint64 time, RateSample sample) {
        now = time;
        while (!points.empty() && points.front().time < now - 900000) points.pop_front();
        std::optional<double> rolling;
        if (sample.state == RateSample::State::valid) {
            long double mean = 0; std::size_t count = 0;
            for (const auto& pt : points) if (pt.sample.state == RateSample::State::valid) {
                ++count; mean += (static_cast<long double>(pt.sample.bytes_per_second[0]) - mean) / count;
            }
            ++count; mean += (static_cast<long double>(sample.bytes_per_second[0]) - mean) / count;
            if (count >= 10) rolling = static_cast<double>(mean);
        }
        points.push_back({time, sample, rolling});
        update();
    }
    void advance(qint64 time) {
        now = time;
        while (!points.empty() && points.front().time < now - 900000) points.pop_front();
        update();
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.fillRect(rect(), QColor("#f5f6ef"));
        QRectF plot = rect().adjusted(65, 15, -15, -35);
        const double scale = axisScale();
        const auto unit = axisUnit();
        p.setPen(QColor("#a7b5a2"));
        for (int i = 0; i <= 5; ++i) { double y = plot.top() + plot.height() * i / 5; p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y)); p.drawText(QRectF(0,y-8,60,16), Qt::AlignRight, rateNumber(scale * (5-i)/5 / unit.divisor)); }
        for (int i = 0; i <= 6; ++i) { double x = plot.left() + plot.width()*i/6; p.drawLine(QPointF(x,plot.top()), QPointF(x,plot.bottom())); }
        p.save(); p.setClipRect(plot);
        for (int series = 0; series < 2; ++series) {
            p.setPen(Qt::NoPen); p.setBrush(series == 0 ? QColor("#168b48") : QColor("#2766b0"));
            for (std::size_t i = 0; i < points.size(); ++i) {
                const auto& pt = points[i];
                if (pt.sample.state != RateSample::State::valid || pt.sample.bytes_per_second[series] <= 0) continue;
                qint64 spacing = 0;
                if (i > 0) spacing = pt.time - points[i-1].time;
                if (i+1 < points.size()) { const auto next = points[i+1].time - pt.time; if (spacing <= 0 || (next > 0 && next < spacing)) spacing = next; }
                const double width = std::clamp(spacing * plot.width() / 900000.0, 1.0, 6.0);
                const double x = plot.right() - (now - pt.time) * plot.width()/900000.0;
                const double y = plotY(pt.sample.bytes_per_second[series], plot, scale);
                p.drawRect(QRectF(x-width/2, y, width, plot.bottom()-y));
            }
        }
        if (showGreenAverage) {
        QPainterPath averagePath; bool connected = false;
        p.setPen(QPen(QColor("#d22b2b"), 2));
        for (std::size_t i = 0; i < points.size(); ++i) {
            const auto& pt = points[i];
            if (!pt.greenAverage) { connected = false; continue; }
            QPointF pos(plot.right() - (now - pt.time) * plot.width()/900000.0, plotY(*pt.greenAverage, plot, scale));
            if (connected) averagePath.lineTo(pos); else averagePath.moveTo(pos);
            connected = true;
            const bool previous = i > 0 && points[i-1].greenAverage.has_value();
            const bool next = i+1 < points.size() && points[i+1].greenAverage.has_value();
            if (!previous && !next) p.drawLine(QPointF(std::max(plot.left(), pos.x()-3), pos.y()), QPointF(std::min(plot.right(), pos.x()+3), pos.y()));
        }
        p.drawPath(averagePath);
        }
        p.restore();
        p.setPen(Qt::black); p.drawText(QRectF(plot.left(), plot.bottom()+5, plot.width(), 20), Qt::AlignCenter, QString("15 minutes  |  %1  |  green: series 1  blue: series 2%2").arg(unit.label).arg(showGreenAverage ? "  red: green average" : ""));
    }
};

class Window : public QWidget {
    friend class WindowTest;
    QLineEdit *host = new QLineEdit, *community = new QLineEdit, *oid1 = new QLineEdit, *oid2 = new QLineEdit;
    QPushButton *swapOids = new QPushButton("Swap Green / Blue OIDs");
    QCheckBox *showAverage = new QCheckBox("Show green average (red)");
    std::array<QLineEdit*, 2> credibleRate{new QLineEdit, new QLineEdit};
    QSpinBox *interval = new QSpinBox, *timeout = new QSpinBox;
    QComboBox *version = new QComboBox, *units = new QComboBox;
    QComboBox *interfaces = new QComboBox;
    QPushButton *discover = new QPushButton("Probe Interfaces");
    QPushButton *cancelDiscovery = new QPushButton("Cancel Discovery");
    QLabel *discoveryStatus = new QLabel;
    QFutureWatcher<DiscoveryResult> discoveryWatcher;
    QFutureWatcher<DiscoveryResult> detailWatcher;
    std::shared_ptr<std::atomic_bool> discoveryCancel;
    std::vector<InterfaceInfo> discovered;
    std::uint64_t discoveryGeneration = 0, runningDiscoveryGeneration = 0;
    int detailSelection = -1;
    bool detailPending = false;
    std::optional<std::uint32_t> startupInterface;
    bool startupDetailPending = false;
    QPushButton *start = new QPushButton("Start"), *stop = new QPushButton("Stop");
    QLabel *status = new QLabel("Stopped");
    QLabel *alternationWarning = new QLabel;
    std::array<QLabel*, 2> current{new QLabel("—"), new QLabel("—")};
    std::array<QLabel*, 2> minimum{new QLabel("—"), new QLabel("—")};
    std::array<QLabel*, 2> average{new QLabel("—"), new QLabel("—")};
    std::array<QLabel*, 2> maximum{new QLabel("—"), new QLabel("—")};
    std::array<QLabel*, 2> headers{new QLabel("Green"), new QLabel("Blue")};
    QToolButton *disclosure = new QToolButton;
    QWidget *configuration = new QWidget;
    Graph *graph = new Graph;
    QTimer timer, graphTimer;
    QElapsedTimer clock;
    QFutureWatcher<ProbeResult> watcher;
    std::shared_ptr<std::atomic_bool> cancel;
    ProbeRequest request;
    RateEngine engine;
    AlternationDetector alternation;
    bool active = false, pending = false;
    bool restartAfterSwap = false;
    int runningInterval = 1000;
    ProbeRequest restartRequest;
    std::array<std::optional<double>, 2> restartLimits{};
    std::function<ProbeResult(const ProbeRequest&, const std::atomic_bool&)> probe = NetSnmpProbe::get;
    std::function<DiscoveryResult(const ProbeRequest&, const std::atomic_bool&)> discoveryProbe = discoverInterfaces;
    std::function<DiscoveryResult(const ProbeRequest&, InterfaceInfo, const std::atomic_bool&)> detailProbe = inspectInterface;
    void updateConfigurationPalette() {
        QPalette panel = configuration->palette();
        const QPalette theme = palette();
        for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
            const QColor background = theme.color(group, QPalette::Window);
            QColor shade = background.lightness() >= 128 ? background.darker(108) : background.lighter(120);
            if (shade == background && background.lightness() < 128) shade = QColor(24, 24, 24);
            panel.setColor(group, QPalette::Window, shade);
            panel.setBrush(group, QPalette::WindowText, theme.brush(group, QPalette::WindowText));
        }
        configuration->setPalette(panel);
    }
    void changeEvent(QEvent* event) override {
        QWidget::changeEvent(event);
        if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange)
            QTimer::singleShot(0, this, [this] { updateConfigurationPalette(); });
    }
    void updateStats() {
        std::array<std::optional<double>, 2> maxima{}, minima{};
        std::array<long double, 2> means{};
        std::size_t validCount = 0;
        for (const auto& point : graph->points) if (point.sample.state == RateSample::State::valid)
            {
            ++validCount;
            for (std::size_t i = 0; i < 2; ++i) {
                if (!maxima[i] || point.sample.bytes_per_second[i] > *maxima[i]) maxima[i] = point.sample.bytes_per_second[i];
                if (point.sample.bytes_per_second[i] > 0 && (!minima[i] || point.sample.bytes_per_second[i] < *minima[i])) minima[i] = point.sample.bytes_per_second[i];
                means[i] += (static_cast<long double>(point.sample.bytes_per_second[i]) - means[i]) / validCount;
            }
            }
        const bool validCurrent = active && !graph->points.empty() && graph->points.back().sample.state == RateSample::State::valid;
        for (std::size_t i = 0; i < 2; ++i) {
            current[i]->setText(validCurrent ? formatRate(graph->points.back().sample.bytes_per_second[i], graph->bits) : "—");
            minimum[i]->setText(minima[i] ? formatRate(*minima[i], graph->bits) : "—");
            average[i]->setText(validCount ? formatRate(static_cast<double>(means[i]), graph->bits) : "—");
            maximum[i]->setText(maxima[i] ? formatRate(*maxima[i], graph->bits) : "—");
        }
    }
    void tick() {
        if (!active) return;
        auto now = clock.elapsed();
        if (pending) { graph->append(now, {}); alternation.reset(); alternationWarning->clear(); status->setText("Missed sample: request still pending"); updateStats(); return; }
        pending = true;
        auto req = request; auto token = cancel; auto run = probe;
        watcher.setFuture(QtConcurrent::run([req, token, run] { return run(req, *token); }));
    }
    void stopSession() {
        restartAfterSwap = false; swapOids->setEnabled(true);
        active = false; timer.stop(); if (cancel) cancel->store(true);
        status->setText("Stopped"); updateStats(); start->setEnabled(!pending); stop->setEnabled(false);
    }
    void startSession(const ProbeRequest& next, const std::array<std::optional<double>, 2>& limits, int intervalMs) {
        request = next; engine.setMaximumCredibleRates(limits); graph->points.clear(); graph->update();
        alternation.reset(); alternationWarning->clear();
        runningInterval = intervalMs;
        clock.start(); cancel = std::make_shared<std::atomic_bool>(false); active = true;
        start->setEnabled(false); stop->setEnabled(true); swapOids->setEnabled(true);
        status->setText("Monitoring"); updateStats(); timer.start(runningInterval); tick();
    }
public:
    Window() {
        setWindowTitle("STG Evolved — development build");
        oid1->setText("1.3.6.1.2.1.31.1.1.1.6.1");
        oid2->setText("1.3.6.1.2.1.31.1.1.1.10.1");
        for (auto* field : {oid1, oid2}) field->setMinimumWidth(qCeil(field->sizeHint().width() * 1.25));
        swapOids->setToolTip("Exchanges OIDs and credible rates, restarting an active monitor.");
        connect(swapOids, &QPushButton::clicked, this, [this] {
            startupInterface.reset(); startupDetailPending = false;
            if (detailPending && discoveryCancel) discoveryCancel->store(true);
            const QString green = oid1->text();
            oid1->setText(oid2->text()); oid2->setText(green);
            const QString greenLimit = credibleRate[0]->text(); credibleRate[0]->setText(credibleRate[1]->text()); credibleRate[1]->setText(greenLimit);
            if (!active) return;
            restartRequest = request;
            restartRequest.measurement_oids = {oid1->text().trimmed().toStdString(), oid2->text().trimmed().toStdString()};
            restartLimits = {};
            for (std::size_t i = 0; i < restartLimits.size(); ++i) {
                const auto text = credibleRate[i]->text().trimmed(); if (text.isEmpty()) continue;
                bool ok = false; const double value = text.toDouble(&ok);
                if (!ok || !std::isfinite(value) || value <= 0) { stopSession(); status->setText("Cannot restart: credible rates must be positive numbers"); return; }
                restartLimits[i] = value;
            }
            if (restartRequest.measurement_oids[0].empty() || restartRequest.measurement_oids[1].empty()) { stopSession(); status->setText("Cannot restart: both OIDs are required"); return; }
            active = false; timer.stop(); if (cancel) cancel->store(true); updateStats();
            if (pending) { restartAfterSwap = true; swapOids->setEnabled(false); start->setEnabled(false); stop->setEnabled(true); status->setText("Restarting with swapped OIDs…"); }
            else startSession(restartRequest, restartLimits, runningInterval);
        });
        for (auto* input : credibleRate) input->setPlaceholderText("Optional, bytes/s (Counter32 wraps)");
        community->setEchoMode(QLineEdit::Password); version->addItems({"SNMP v2c", "SNMP v1"});
        units->addItems({"Bytes/s (B/s)", "Bits/s (b/s)"});
        units->setCurrentIndex(1);
        graph->bits = true;
        interval->setRange(100, 2000000000); interval->setValue(2000); interval->setSuffix(" ms");
        timeout->setRange(100, 60000); timeout->setValue(3000); timeout->setSuffix(" ms");
        auto form = new QFormLayout(configuration);
        form->addRow("Host (or host:port)", host); form->addRow("Community", community); form->addRow("Version", version);
        auto pairs = new QGridLayout;
        auto paired = [pairs](int row, const QString& leftText, QWidget* left, const QString& rightText, QWidget* right) {
            auto leftLabel = new QLabel(leftText); leftLabel->setBuddy(left);
            auto rightLabel = new QLabel(rightText); rightLabel->setBuddy(right);
            pairs->addWidget(leftLabel, row, 0); pairs->addWidget(left, row, 1);
            pairs->addWidget(rightLabel, row, 2); pairs->addWidget(right, row, 3);
        };
        paired(0, "Green counter OID", oid1, "Blue counter OID", oid2);
        paired(1, "Green max credible bytes/s", credibleRate[0], "Blue max credible bytes/s", credibleRate[1]);
        paired(2, "Poll interval", interval, "Request timeout", timeout);
        pairs->setColumnStretch(1, 1); pairs->setColumnStretch(3, 1);
        interval->setMaximumWidth(interval->sizeHint().width()); timeout->setMaximumWidth(timeout->sizeHint().width());
        form->addRow(pairs);
        showAverage->setChecked(true);
        auto controls = new QHBoxLayout; controls->addWidget(swapOids); controls->addWidget(showAverage); controls->addStretch(); form->addRow(controls);
        connect(showAverage, &QCheckBox::toggled, this, [this](bool visible) { graph->showGreenAverage = visible; graph->update(); });
        auto discoveryButtons = new QHBoxLayout; discoveryButtons->addWidget(discover); discoveryButtons->addWidget(cancelDiscovery);
        cancelDiscovery->setEnabled(false);
        form->insertRow(3, discoveryButtons); form->insertRow(4, "Interface", interfaces); form->insertRow(5, discoveryStatus);
        interfaces->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        interfaces->setMinimumContentsLength(45);
        interfaces->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        interfaces->view()->setMinimumWidth(interfaces->sizeHint().width());
        connect(cancelDiscovery, &QPushButton::clicked, this, [this] { startupInterface.reset(); startupDetailPending = false; if (discoveryCancel) discoveryCancel->store(true); cancelDiscovery->setEnabled(false); discoveryStatus->setText("Cancelling discovery…"); });
        interfaces->addItem("Select an interface");
        connect(discover, &QPushButton::clicked, this, [this] {
            if (active || pending || discoveryWatcher.isRunning()) { discoveryStatus->setText("Stop monitoring before discovery"); return; }
            if (host->text().trimmed().isEmpty() || community->text().isEmpty()) { discoveryStatus->setText("Enter host and community first"); return; }
            ProbeRequest query; query.target = host->text().trimmed().toStdString(); query.community = community->text().toStdString();
            query.version = version->currentIndex() == 0 ? SnmpVersion::v2c : SnmpVersion::v1; query.timeout_ms = timeout->value();
            discoveryCancel = std::make_shared<std::atomic_bool>(false); auto token = discoveryCancel;
            runningDiscoveryGeneration = discoveryGeneration;
            discover->setEnabled(false); cancelDiscovery->setEnabled(true); start->setEnabled(false); host->setEnabled(false); community->setEnabled(false); version->setEnabled(false); interfaces->setEnabled(false);
            discoveryStatus->setText("Discovering interfaces…");
            auto run = discoveryProbe;
            discoveryWatcher.setFuture(QtConcurrent::run([query, token, run] { return run(query, *token); }));
        });
        connect(&discoveryWatcher, &QFutureWatcher<DiscoveryResult>::finished, this, [this] {
            discover->setEnabled(true); cancelDiscovery->setEnabled(false); start->setEnabled(!pending); host->setEnabled(true); community->setEnabled(true); version->setEnabled(true); interfaces->setEnabled(true);
            auto result = discoveryWatcher.result();
            if (discoveryCancel && discoveryCancel->load()) { startupInterface.reset(); discoveryStatus->setText("Discovery cancelled; existing settings unchanged"); return; }
            if (runningDiscoveryGeneration != discoveryGeneration) { startupInterface.reset(); discoveryStatus->setText("Connection changed; discovery result discarded"); return; }
            if (result.state != ProbeState::ok) { startupInterface.reset(); discoveryStatus->setText(QString::fromStdString(result.diagnostic) + "; existing settings unchanged"); return; }
            discovered = std::move(result.interfaces); interfaces->clear(); interfaces->addItem("Select an interface");
            for (const auto& entry : discovered) {
                QString label = QString::fromStdString(entry.name);
                const QString description = QString::fromStdString(entry.description);
                if (!description.isEmpty() && description != label) { if (!label.isEmpty()) label += " — "; label += description; }
                interfaces->addItem(label + " (ifIndex " + QString::number(entry.index) + ")");
            }
            interfaces->setEditable(discovered.size() >= 50);
            interfaces->view()->setMinimumWidth(interfaces->sizeHint().width());
            if (interfaces->isEditable()) {
                interfaces->setInsertPolicy(QComboBox::NoInsert);
                interfaces->completer()->setCaseSensitivity(Qt::CaseInsensitive);
                interfaces->completer()->setFilterMode(Qt::MatchContains);
            }
            discoveryStatus->setText(discovered.empty() ? "No up/up interfaces found" : "Select an up/up interface");
            if (startupInterface) {
                auto it = std::find_if(discovered.begin(), discovered.end(), [this](const InterfaceInfo& item) { return item.index == *startupInterface; });
                if (it == discovered.end()) { startupInterface.reset(); discoveryStatus->setText("Requested interface not found among up/up interfaces"); return; }
                const int selected = static_cast<int>(std::distance(discovered.begin(), it)) + 1;
                startupInterface.reset(); startupDetailPending = true;
                interfaces->setCurrentIndex(selected); interfaces->activated(selected);
            }
        });
        connect(interfaces, &QComboBox::activated, this, [this](int selection) {
            if (active || detailWatcher.isRunning() || selection <= 0 || static_cast<std::size_t>(selection) > discovered.size()) return;
            auto entry = discovered[static_cast<std::size_t>(selection - 1)];
            detailSelection = selection;
            ProbeRequest query; query.target = host->text().trimmed().toStdString(); query.community = community->text().toStdString(); query.version = version->currentIndex() == 0 ? SnmpVersion::v2c : SnmpVersion::v1; query.timeout_ms = timeout->value();
            discoveryCancel = std::make_shared<std::atomic_bool>(false); auto token = discoveryCancel; auto run = detailProbe; runningDiscoveryGeneration = discoveryGeneration;
            detailPending = true;
            discover->setEnabled(false); cancelDiscovery->setEnabled(true); start->setEnabled(false); interfaces->setEnabled(false); discoveryStatus->setText("Checking selected interface…");
            detailWatcher.setFuture(QtConcurrent::run([run, query, entry, token] { return run(query, entry, *token); }));
        });
        connect(&detailWatcher, &QFutureWatcher<DiscoveryResult>::finished, this, [this] {
            detailPending = false;
            discover->setEnabled(true); cancelDiscovery->setEnabled(false); start->setEnabled(!pending); interfaces->setEnabled(true);
            const auto result = detailWatcher.result();
            if (discoveryCancel && discoveryCancel->load()) { startupDetailPending = false; discoveryStatus->setText("Discovery cancelled; settings unchanged"); return; }
            if (runningDiscoveryGeneration != discoveryGeneration) { startupDetailPending = false; discoveryStatus->setText("Connection changed; result discarded"); return; }
            if (interfaces->currentIndex() != detailSelection) { startupDetailPending = false; discoveryStatus->setText("Interface selection changed; result discarded"); return; }
            if (result.state != ProbeState::ok || result.interfaces.size() != 1) { startupDetailPending = false; discoveryStatus->setText(QString::fromStdString(result.diagnostic) + "; settings unchanged"); return; }
            const auto& entry = result.interfaces[0];
            const QString suffix = QString::number(entry.index);
            oid1->setText((entry.high_capacity ? "1.3.6.1.2.1.31.1.1.1.6." : "1.3.6.1.2.1.2.2.1.10.") + suffix);
            oid2->setText((entry.high_capacity ? "1.3.6.1.2.1.31.1.1.1.10." : "1.3.6.1.2.1.2.2.1.16.") + suffix);
            for (auto* field : credibleRate) field->setText(entry.maximum_bytes_per_second ? QString::number(*entry.maximum_bytes_per_second, 'g', 15) : QString());
            discoveryStatus->setText(entry.maximum_bytes_per_second ? "Interface selected" : "Interface selected; speed unknown, credible rates left blank");
            if (startupDetailPending) { startupDetailPending = false; start->click(); }
        });
        auto clearDiscovery = [this] { ++discoveryGeneration; startupInterface.reset(); startupDetailPending = false; discovered.clear(); interfaces->clear(); interfaces->addItem("Select an interface"); discoveryStatus->clear(); };
        connect(host, &QLineEdit::textChanged, this, [clearDiscovery](const QString&) { clearDiscovery(); });
        connect(community, &QLineEdit::textChanged, this, [clearDiscovery](const QString&) { clearDiscovery(); });
        connect(version, &QComboBox::currentIndexChanged, this, [clearDiscovery](int) { clearDiscovery(); });
        auto cancelAutoStart = [this](const QString&) { startupInterface.reset(); startupDetailPending = false; if (detailPending && discoveryCancel) discoveryCancel->store(true); };
        for (auto* field : {oid1, oid2, credibleRate[0], credibleRate[1]}) connect(field, &QLineEdit::textEdited, this, cancelAutoStart);
        auto versionNote = new QLabel("SNMPv1 does not support Counter64; enter Counter32 OIDs.");
        versionNote->setWordWrap(true); versionNote->setVisible(false); form->addRow(versionNote);
        connect(version, &QComboBox::currentIndexChanged, versionNote, [versionNote](int index) { versionNote->setVisible(index == 1); });
        disclosure->setText("Configuration"); disclosure->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); disclosure->setCheckable(true); disclosure->setChecked(true); disclosure->setArrowType(Qt::DownArrow);
        configuration->setAutoFillBackground(true);
        updateConfigurationPalette();
        auto buttons = new QHBoxLayout; buttons->addWidget(start); buttons->addWidget(stop); stop->setEnabled(false);
        auto table = new QGridLayout;
        table->addWidget(new QLabel("15-minute window"), 0, 0);
        table->addWidget(new QLabel("Current"), 1, 0); table->addWidget(new QLabel("Minimum (excluding zero)"), 2, 0); table->addWidget(new QLabel("Average"), 3, 0); table->addWidget(new QLabel("Maximum"), 4, 0);
        for (int i = 0; i < 2; ++i) { headers[i]->setAlignment(Qt::AlignRight | Qt::AlignVCenter); current[i]->setAlignment(Qt::AlignRight | Qt::AlignVCenter); minimum[i]->setAlignment(Qt::AlignRight | Qt::AlignVCenter); average[i]->setAlignment(Qt::AlignRight | Qt::AlignVCenter); maximum[i]->setAlignment(Qt::AlignRight | Qt::AlignVCenter); table->addWidget(headers[i], 0, i+1); table->addWidget(current[i], 1, i+1); table->addWidget(minimum[i], 2, i+1); table->addWidget(average[i], 3, i+1); table->addWidget(maximum[i], 4, i+1); table->setColumnStretch(i+1, 1); }
        auto statusRow = new QHBoxLayout; statusRow->addWidget(status, 1); statusRow->addWidget(units);
        alternationWarning->setWordWrap(true);
        auto layout = new QVBoxLayout(this); layout->addWidget(disclosure); layout->addWidget(configuration); layout->addLayout(buttons); layout->addLayout(statusRow); layout->addWidget(alternationWarning); layout->addLayout(table); layout->addWidget(graph);
        connect(disclosure, &QToolButton::toggled, this, [this](bool expanded) {
            const int oldHeight = height();
            const int sectionHeight = configuration->sizeHint().height() + this->layout()->spacing();
            configuration->setVisible(expanded); disclosure->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
            this->layout()->invalidate(); this->layout()->activate();
            resize(width(), std::max(minimumSizeHint().height(), oldHeight + (expanded ? sectionHeight : -sectionHeight)));
        });
        connect(start, &QPushButton::clicked, this, [this] {
            if (host->text().trimmed().isEmpty() || community->text().isEmpty() || oid1->text().trimmed().isEmpty() || oid2->text().trimmed().isEmpty()) { status->setText("Enter host, community, and both OIDs"); return; }
            std::array<std::optional<double>, 2> limits{};
            for (std::size_t i = 0; i < limits.size(); ++i) {
                const auto text = credibleRate[i]->text().trimmed();
                if (text.isEmpty()) continue;
                bool ok = false; const double value = text.toDouble(&ok);
                if (!ok || !std::isfinite(value) || value <= 0) { status->setText("Maximum credible rates must be positive numbers in bytes/s"); return; }
                limits[i] = value;
            }
            request.target = host->text().trimmed().toStdString(); request.community = community->text().toStdString(); request.version = version->currentIndex() == 0 ? SnmpVersion::v2c : SnmpVersion::v1; request.measurement_oids = {oid1->text().trimmed().toStdString(), oid2->text().trimmed().toStdString()}; request.timeout_ms = timeout->value();
            startSession(request, limits, interval->value());
        });
        connect(stop, &QPushButton::clicked, this, [this] { stopSession(); });
        connect(&timer, &QTimer::timeout, this, [this] { tick(); });
        connect(&graphTimer, &QTimer::timeout, this, [this] { if (clock.isValid()) { graph->advance(clock.elapsed()); updateStats(); } });
        connect(units, &QComboBox::currentIndexChanged, this, [this](int index) { graph->bits = index == 1; graph->update(); updateStats(); });
        graphTimer.start(1000);
        connect(&watcher, &QFutureWatcher<ProbeResult>::finished, this, [this] {
            pending = false;
            if (restartAfterSwap) { restartAfterSwap = false; startSession(restartRequest, restartLimits, runningInterval); return; }
            if (!active) { start->setEnabled(true); return; }
            auto result = watcher.result(); auto sample = engine.accept(result, clock.elapsed()); graph->append(clock.elapsed(), sample);
            alternationWarning->setText(alternation.add(sample) ? "Alternating rates detected. Counters may update slower than polling, or traffic may be bursty; consider a longer polling interval." : "");
            if (sample.state == RateSample::State::valid) status->setText("Monitoring");
            else status->setText(result.state == ProbeState::ok ? "Baseline / counter discontinuity" : "SNMP request failed");
            updateStats();
        });
        resize(800, 700);
    }
    void applyStartup(const StartupOptions& options) {
        host->setText(options.host); community->setText(options.community);
        version->setCurrentIndex(options.version == "1" ? 1 : 0);
        startupInterface = options.probeIndex;
        if (options.probe) QTimer::singleShot(0, this, [this] { discover->click(); });
    }
    ~Window() override { if (cancel) cancel->store(true); if (discoveryCancel) discoveryCancel->store(true); watcher.waitForFinished(); discoveryWatcher.waitForFinished(); detailWatcher.waitForFinished(); }
};

#ifndef STG_WINDOW_TEST
int main(int argc, char** argv) {
    QStringList args; for (int i = 0; i < argc; ++i) args.append(QString::fromLocal8Bit(argv[i]));
    const auto options = parseStartup(args);
    if (!options.ok) { QTextStream(stderr) << options.error << Qt::endl; return 2; }
    if (options.help) { QTextStream(stdout) << usage; return 0; }
#ifdef Q_OS_MACOS
    constexpr auto detachedChild = "STG_EVOLVED_DETACHED_CHILD";
    if (qEnvironmentVariableIsSet(detachedChild)) {
        qunsetenv(detachedChild);
    } else {
        QProcess launcher;
        QString executable = args.first();
        if (executable.contains('/')) executable = QFileInfo(executable).absoluteFilePath();
        else executable = QStandardPaths::findExecutable(executable);
        if (executable.isEmpty()) { QTextStream(stderr) << "Unable to locate the STG Evolved executable." << Qt::endl; return 1; }
        launcher.setProgram(executable);
        launcher.setArguments(args.mid(1));
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert(detachedChild, "1");
        launcher.setProcessEnvironment(environment);
        launcher.setStandardInputFile(QProcess::nullDevice());
        launcher.setStandardOutputFile(QProcess::nullDevice());
        launcher.setStandardErrorFile(QProcess::nullDevice());
        if (!launcher.startDetached()) { QTextStream(stderr) << "Unable to start STG Evolved." << Qt::endl; return 1; }
        return 0;
    }
#endif
    SocketRuntime sockets;
    if (!sockets.ready()) { QTextStream(stderr) << "Unable to initialize network sockets." << Qt::endl; return 1; }
    QApplication app(argc, argv); Window window; window.show(); window.applyStartup(options); return app.exec();
}
#endif
