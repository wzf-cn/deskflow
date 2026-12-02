/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "base/Log.h"
#include "deskflow/ipc/IpcServer.h"

#include <QLocalSocket>
#include <QTest>
#include <QUuid>

class RecordingIpcServer : public deskflow::core::ipc::IpcServer
{
public:
  explicit RecordingIpcServer(const QString &name) : IpcServer(nullptr, name, "test")
  {
  }
  QStringList received;

private:
  void processCommand(QLocalSocket *, const QString &, const QStringList &parts) override
  {
    received.append(parts.join('='));
  }
};

class IpcServerTests : public QObject
{
  Q_OBJECT
  Log m_log;

private Q_SLOTS:
  void fragmentedAndCoalescedCommands()
  {
    const auto name = "deskflow-calibration-test-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
    RecordingIpcServer server(name);
    server.listen();
    QLocalSocket first;
    QLocalSocket second;
    first.connectToServer(name);
    second.connectToServer(name);
    QVERIFY(first.waitForConnected(2000));
    QVERIFY(second.waitForConnected(2000));
    first.write("calibration=first");
    first.flush();
    QTest::qWait(20);
    QVERIFY(server.received.isEmpty());
    second.write("calibration=other\n");
    second.flush();
    QTRY_COMPARE(server.received.size(), 1);
    QCOMPARE(server.received[0], "calibration=other");
    first.write("-part\ncalibration=second\ncalibration=third");
    first.flush();
    QTRY_COMPARE(server.received.size(), 3);
    QCOMPARE(server.received[1], "calibration=first-part");
    QCOMPARE(server.received[2], "calibration=second");
    first.write("-part\n");
    first.flush();
    QTRY_COMPARE(server.received.size(), 4);
    QCOMPARE(server.received[3], "calibration=third-part");
    first.disconnectFromServer();
    second.disconnectFromServer();
    QCoreApplication::processEvents();
  }
};

QTEST_GUILESS_MAIN(IpcServerTests)
#include "IpcServerTests.moc"
