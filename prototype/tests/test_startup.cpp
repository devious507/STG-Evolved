// SPDX-License-Identifier: GPL-3.0-or-later
#include <QProcess>
#include <QProcessEnvironment>
#include <QSet>
#include <QTest>
#include <csignal>
#include <unistd.h>

class StartupTest : public QObject {
    Q_OBJECT

    QSet<qint64> matchingProcesses(const QString& argument = {}) {
        QProcess ps;
        ps.start("/bin/ps", {"-ax", "-o", "pid=", "-o", "command="});
        if (!ps.waitForFinished(3000) || ps.exitCode() != 0) return {};
        QSet<qint64> result;
        const auto lines = QString::fromLocal8Bit(ps.readAllStandardOutput()).split('\n');
        const QString program = QString::fromUtf8(STG_APP_PATH);
        for (const auto& line : lines) {
            const auto trimmed = line.trimmed();
            const auto separator = trimmed.indexOf(' ');
            if (separator < 0) continue;
            bool ok = false;
            const qint64 pid = trimmed.left(separator).toLongLong(&ok);
            const QString command = trimmed.mid(separator).trimmed();
            if (ok && (command == program || command.startsWith(program + ' ')) &&
                (argument.isEmpty() || command.contains(argument))) result.insert(pid);
        }
        return result;
    }

    void launchAndCheck(const QStringList& arguments, const QString& marker = {}) {
        const auto before = matchingProcesses(marker);
        QProcess launcher;
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.remove("STG_EVOLVED_DETACHED_CHILD");
        environment.insert("QT_QPA_PLATFORM", "offscreen");
        launcher.setProcessEnvironment(environment);
        launcher.start(QString::fromUtf8(STG_APP_PATH), arguments);
        QVERIFY(launcher.waitForStarted(3000));
        QVERIFY2(launcher.waitForFinished(3000), "Launcher did not return promptly");
        QCOMPARE(launcher.exitStatus(), QProcess::NormalExit);
        QCOMPARE(launcher.exitCode(), 0);

        QSet<qint64> children;
        QTRY_VERIFY_WITH_TIMEOUT(!(children = matchingProcesses(marker) - before).isEmpty(), 3000);
        QCOMPARE(children.size(), 1);
        const qint64 pid = *children.begin();
        QTest::qWait(300);
        const bool alive = ::kill(static_cast<pid_t>(pid), 0) == 0;
        ::kill(static_cast<pid_t>(pid), SIGTERM);
        QVERIFY2(alive, "GUI child exited immediately after launch");
    }

private slots:
    void helpAndInvalidArgumentsRemainSynchronous() {
        QProcess help;
        help.start(QString::fromUtf8(STG_APP_PATH), {"--help"});
        QVERIFY(help.waitForFinished(3000));
        QCOMPARE(help.exitCode(), 0);
        QVERIFY(help.readAllStandardOutput().contains("Usage: stg_evolved"));

        QProcess invalid;
        invalid.start(QString::fromUtf8(STG_APP_PATH), {"--probe"});
        QVERIFY(invalid.waitForFinished(3000));
        QCOMPARE(invalid.exitCode(), 2);
        QVERIFY(invalid.readAllStandardError().contains("--probe requires"));
    }

    void launchesWithoutArguments() { launchAndCheck({}); }

    void launchesWithIndexedProbe() {
        const QString host = QString("stg-startup-%1.invalid").arg(QCoreApplication::applicationPid());
        const QString expectedArguments = "-c example -v 2c --probe 5 " + host;
        launchAndCheck({"-c", "example", "-v", "2c", "--probe", "5", host}, expectedArguments);
    }
};

QTEST_GUILESS_MAIN(StartupTest)
#include "test_startup.moc"
