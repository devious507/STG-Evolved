// SPDX-License-Identifier: GPL-3.0-or-later
#include "stg/feasibility/net_snmp_probe.h"

#include <QtTest/QTest>

using stg::feasibility::NetSnmpProbe;

class Counter64Test final : public QObject {
    Q_OBJECT

private slots:
    void retains_values_above_double_precision_limit() {
        QCOMPARE(NetSnmpProbe::counter64_from_words(0x00200000U, 1U), UINT64_C(9007199254740993));
    }

    void combines_maximum_words_without_signed_truncation() {
        QCOMPARE(NetSnmpProbe::counter64_from_words(UINT32_MAX, UINT32_MAX), UINT64_MAX);
    }
};

QTEST_APPLESS_MAIN(Counter64Test)
#include "test_counter64.moc"
