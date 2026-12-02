/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "common/EdgeCalibration.h"
#include "common/Settings.h"
#include "gui/config/ServerConfig.h"
#include "gui/core/CoreProcess.h"
#include "gui/dialogs/EdgeCalibrationDialog.h"
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTextStream>
#include <limits>

using namespace deskflow::calibration;

class EdgeCalibrationTests : public QObject
{
  Q_OBJECT
  QTemporaryDir m_directory;
private Q_SLOTS:
  void initTestCase()
  {
    QVERIFY(m_directory.isValid());
    Settings::setSettingsFile(m_directory.filePath("Deskflow.conf"));
    Settings::setStateFile(m_directory.filePath("Deskflow.state"));
  }
  void invalidRanges()
  {
    QVERIFY(!Range({0, 0}).valid());
    QVERIFY(!Range({75, 25}).valid());
    QVERIFY(!Range({-1, 100}).valid());
    QVERIFY(!Range({0, std::numeric_limits<double>::infinity()}).valid());
    QVERIFY(!Range({std::numeric_limits<double>::quiet_NaN(), 100}).valid());
    QVERIFY(!Range::fromJson({}).valid());
    QVERIFY(Range({0, 100}).valid());
    QVERIFY(Range({10, 10.01}).valid());
    QVERIFY(Range({99.99, 100}).valid());
    QVERIFY(!Range({10, 10.009}).valid());
  }
  void bidirectionalLinks()
  {
    Link link{"desktop", "laptop", "left", {12.3456, 85.5}, {0, 100}, false};
    QCOMPARE(link.text(), "left(12.3456,85.5000) = laptop(0.0000,100.0000)");
    QCOMPARE(link.text(true), "right(0.0000,100.0000) = desktop(12.3456,85.5000)");
    for (const auto &edge : {"left", "right", "up", "down"}) {
      link.edge = edge;
      QCOMPARE(opposite(opposite(edge)), QString(edge));
      QVERIFY(link.text(true).startsWith(opposite(edge)));
    }
    link.fullEdge = true;
    QCOMPARE(link.text(), "down = laptop");
    QCOMPARE(link.local.start, 12.3456);
    QCOMPARE(link.remote.end, 100.0);
  }
  void ipcFraming()
  {
    QJsonObject o{{"peer", "screen"}, {"message", QJsonObject{{"session", "test"}, {"action", "start"}}}};
    const auto text = encode(o);
    QVERIFY(!text.contains('='));
    QVERIFY(!text.contains('\n'));
    QCOMPARE(decode(text), o);
    QVERIFY(decode(QString(10000, 'a')).isEmpty());
    QVERIFY(decode("not-json").isEmpty());
    QVERIFY(decode(text + "!").isEmpty());
    QVERIFY(encode({{"large", QString(10000, 'x')}}).isEmpty());
  }
  void persistenceAndConfig()
  {
    Settings::setValue(Settings::Core::ComputerName, "desktop");
    Settings::setValue(Settings::Server::GridWidth, 5);
    Settings::setValue(Settings::Server::GridHeight, 3);
    auto &s = Settings::proxy();
    s.beginGroup("internalConfig");
    s.beginWriteArray("screens");
    for (int i = 0; i < 15; ++i) {
      s.setArrayIndex(i);
      s.setValue("name", i == 7 ? "desktop" : i == 6 ? "laptop" : "");
    }
    s.endArray();
    s.endGroup();
    ServerConfig config;
    QCOMPARE(config.calibrationLinks().size(), 1);
    auto link = config.calibrationLinks().first();
    QCOMPARE(link.edge, "left");
    link.local = {20.25, 80.75};
    link.remote = {0, 100};
    link.fullEdge = false;
    config.setCalibration(link);
    QString text;
    QTextStream out(&text);
    out << config;
    QVERIFY(text.contains("left(20.2500,80.7500) = laptop(0.0000,100.0000)"));
    QVERIFY(text.contains("right(0.0000,100.0000) = desktop(20.2500,80.7500)"));
    config.commit();
    ServerConfig recalled;
    QCOMPARE(recalled.calibrationLinks().first().json(), link.json());
    auto draft = recalled;
    link.fullEdge = true;
    draft.setCalibration(link);
    QVERIFY(!(draft == recalled));
    QVERIFY(!recalled.calibrationLinks().first().fullEdge);
    text.clear();
    out.seek(0);
    out << draft;
    QVERIFY(text.contains("left = laptop"));
    QVERIFY(text.contains("right = desktop"));
    QVERIFY(!text.contains("left("));
    draft.commit();
    ServerConfig full;
    QCOMPARE(full.calibrationLinks().first().local.start, 20.25);
    // Moving the peer away makes the stored calibration dormant.
    s.beginGroup("internalConfig");
    s.beginWriteArray("screens");
    s.setArrayIndex(6);
    s.setValue("name", "");
    s.setArrayIndex(0);
    s.setValue("name", "laptop");
    s.endArray();
    s.endGroup();
    ServerConfig moved;
    QVERIFY(moved.calibrationLinks().isEmpty());
  }
  void markersKeyboardAndBounds()
  {
    EdgeMarkers markers("desktop", "left", false);
    markers.resize(400, 501);
    markers.setRange({25, 75});
    markers.show();
    QTest::keyClick(&markers, Qt::Key_Down);
    QVERIFY(std::abs(markers.range().start - 25.2) < 0.0001);
    QTest::keyClick(&markers, Qt::Key_Down, Qt::ShiftModifier);
    QVERIFY(std::abs(markers.range().start - 27.2) < 0.0001);
    QTest::keyClick(&markers, Qt::Key_Space);
    QTest::keyClick(&markers, Qt::Key_Up);
    QVERIFY(std::abs(markers.range().end - 74.8) < 0.0001);
    markers.setRange({0, 0.02});
    QTest::keyClick(&markers, Qt::Key_Up, Qt::ShiftModifier);
    QVERIFY(markers.range().valid());
    markers.setFullEdge(true);
    QCOMPARE(markers.range().start, 0.0);
  }
  void horizontalMarkersAndDrag()
  {
    EdgeMarkers markers("desktop", "up", false);
    markers.resize(501, 400);
    markers.show();
    QTest::keyClick(&markers, Qt::Key_Right);
    QVERIFY(std::abs(markers.range().start - 25.2) < 0.0001);
    QTest::mousePress(&markers, Qt::LeftButton, Qt::NoModifier, QPoint(126, 20));
    QTest::mouseMove(&markers, QPoint(200, 20));
    QTest::mouseRelease(&markers, Qt::LeftButton, Qt::NoModifier, QPoint(200, 20));
    QVERIFY(std::abs(markers.range().start - 40.0) < 0.0001);
    markers.setRange({99.98, 99.99});
    QTest::keyClick(&markers, Qt::Key_Space);
    QTest::keyClick(&markers, Qt::Key_Right, Qt::ShiftModifier);
    QVERIFY(markers.range().valid());
    QCOMPARE(markers.range().end, 100.0);
  }
  void dialogModePreservesPositions()
  {
    const Link original{"desktop", "laptop", "left", {20.25, 80.75}, {10, 90}, false};
    EdgeCalibrationDialog dialog(original, nullptr);
    auto *mode = dialog.findChild<QComboBox *>();
    QVERIFY(mode);
    mode->setCurrentIndex(1);
    QCOMPARE(dialog.value().text(), "left = laptop");
    QCOMPARE(dialog.value().local.json(), original.local.json());
    QCOMPARE(dialog.value().remote.json(), original.remote.json());
    mode->setCurrentIndex(0);
    QCOMPARE(dialog.value().json(), original.json());
    const auto values = dialog.findChildren<QDoubleSpinBox *>();
    QCOMPARE(values.size(), 4);
    values[0]->setValue(100);
    QVERIFY(dialog.value().valid());
    values[1]->setValue(0);
    QVERIFY(dialog.value().valid());
    dialog.reject();
    QCOMPARE(original.local.start, 20.25);
  }
  void localOverlayClosesWithDialog()
  {
    if (QGuiApplication::screens().size() != 1)
      QSKIP("Live overlays require one active monitor");
    EdgeCalibrationDialog dialog({"desktop", "laptop", "left"}, nullptr);
    dialog.setModal(true);
    dialog.show();
    QPushButton *preview = nullptr;
    for (auto *button : dialog.findChildren<QPushButton *>())
      if (button->text() == "Preview on this screen")
        preview = button;
    QVERIFY(preview);
    preview->click();
    QPointer<EdgeMarkers> overlay;
    for (auto *markers : dialog.findChildren<EdgeMarkers *>())
      if (markers->isWindow())
        overlay = markers;
    QVERIFY(overlay);
    QCOMPARE(overlay->parentWidget(), &dialog);
    QTest::keyClick(overlay, Qt::Key_Down);
    QVERIFY(dialog.value().local.start > 25);
    dialog.reject();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(overlay.isNull());
  }
  void remoteSessionIsolationAndCleanup()
  {
    if (QGuiApplication::screens().size() != 1)
      QSKIP("Live overlays require one active monitor");
    ServerConfig config;
    deskflow::gui::CoreProcess core(config);
    core.setMode(Settings::CoreMode::Client);
    RemoteEdgeCalibration remote(&core, nullptr);
    const QJsonObject start{
        {"action", "start"},
        {"session", "test-session"},
        {"edge", "right"},
        {"range", Range{20, 80}.json()},
        {"fullEdge", false}
    };
    Q_EMIT core.calibrationReceived({}, start);
    QPointer<EdgeMarkers> overlay;
    for (auto *widget : QApplication::topLevelWidgets())
      if (auto *markers = qobject_cast<EdgeMarkers *>(widget))
        overlay = markers;
    QVERIFY(overlay);
    QCOMPARE(overlay->range().start, 20.0);
    Q_EMIT core.calibrationReceived({}, {{"action", "stop"}, {"session", "different-session"}});
    QVERIFY(overlay->isVisible());
    Q_EMIT core.calibrationReceived(
        {}, {{"action", "update"}, {"session", "test-session"}, {"range", Range{30, 70}.json()}, {"fullEdge", true}}
    );
    QCOMPARE(overlay->range().start, 30.0);
    Q_EMIT core.calibrationReceived(
        {}, {{"action", "update"}, {"session", "test-session"}, {"range", Range{80, 20}.json()}}
    );
    QCOMPARE(overlay->range().start, 30.0);
    Q_EMIT core.calibrationReceived({}, {{"action", "stop"}, {"session", "test-session"}});
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(overlay.isNull());
    Q_EMIT core.calibrationReceived({}, start);
    for (auto *widget : QApplication::topLevelWidgets())
      if (auto *markers = qobject_cast<EdgeMarkers *>(widget))
        overlay = markers;
    QVERIFY(overlay);
    Q_EMIT core.connectionStateChanged(deskflow::core::ConnectionState::Disconnected);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(overlay.isNull());
  }
};

QTEST_MAIN(EdgeCalibrationTests)
#include "EdgeCalibrationTests.moc"
