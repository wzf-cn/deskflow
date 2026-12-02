/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "EdgeCalibrationDialog.h"
#include "gui/core/CoreProcess.h"
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QSignalBlocker>
#include <QUuid>
#include <QVBoxLayout>
#include <algorithm>

using namespace deskflow::calibration;
using deskflow::gui::CoreProcess;

EdgeMarkers::EdgeMarkers(const QString &name, const QString &edge, bool overlay, QWidget *parent)
    : QWidget(parent),
      m_name(name),
      m_edge(edge),
      m_overlay(overlay)
{
  setFocusPolicy(Qt::StrongFocus);
  setAccessibleName(tr("Edge alignment markers for %1").arg(name));
  setMinimumSize(240, 220);
  if (overlay) {
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Deskflow edge calibration"));
    auto *done = new QPushButton(tr("Finish calibration (Esc)"), this);
    done->move(24, 24);
    done->adjustSize();
    connect(done, &QPushButton::clicked, this, &QWidget::close);
  }
}

bool EdgeMarkers::vertical() const
{
  return m_edge == "left" || m_edge == "right";
}
void EdgeMarkers::setRange(Range range)
{
  if (range.valid()) {
    m_range = range;
    update();
  }
}
void EdgeMarkers::setFullEdge(bool full)
{
  m_full = full;
  update();
}

void EdgeMarkers::paintEvent(QPaintEvent *)
{
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  p.fillRect(rect(), QColor("#14272d"));
  p.setPen(QColor("#cee4e5"));
  auto font = p.font();
  font.setPointSize(m_overlay ? 18 : 12);
  p.setFont(font);
  p.drawText(rect().adjusted(28, 58, -28, -60), Qt::AlignCenter, m_name);
  font.setPointSize(m_overlay ? 11 : 9);
  p.setFont(font);
  p.drawText(
      rect().adjusted(18, 100, -18, -16), Qt::AlignHCenter | Qt::AlignBottom | Qt::TextWordWrap,
      tr("Align matching colors. Drag or use arrow keys (1 logical pixel). Shift: 10 pixels. Space: next marker.")
  );
  const double length = (vertical() ? height() : width()) - 1;
  const int edgePosition = m_edge == "left" || m_edge == "up" ? 0 : (vertical() ? width() : height()) - 1;
  const double start = m_full ? 0 : length * m_range.start / 100;
  const double end = m_full ? length : length * m_range.end / 100;
  p.setPen(QPen(QColor("#4bbda7"), 9));
  if (vertical())
    p.drawLine(QPointF(edgePosition, start), QPointF(edgePosition, end));
  else
    p.drawLine(QPointF(start, edgePosition), QPointF(end, edgePosition));
  const QColor colors[] = {QColor("#50bdff"), QColor("#ffad55")};
  for (int i = 0; i < 2; ++i) {
    const double pos = length * (i == 0 ? m_range.start : m_range.end) / 100;
    const int inward = edgePosition == 0 ? 130 : edgePosition - 130;
    p.setPen(QPen(colors[i], m_selected == i && hasFocus() ? 7 : 4));
    if (vertical())
      p.drawLine(QPointF(edgePosition, pos), QPointF(inward, pos));
    else
      p.drawLine(QPointF(pos, edgePosition), QPointF(pos, inward));
    const QString label = QStringLiteral("%1  %2%").arg(i + 1).arg(i == 0 ? m_range.start : m_range.end, 0, 'f', 2);
    p.setPen(colors[i]);
    if (vertical())
      p.drawText(
          QRectF(std::min(edgePosition, inward) + 12, std::clamp(pos - 27, 4.0, height() - 28.0), 118, 24), label
      );
    else
      p.drawText(
          QRectF(std::clamp(pos - 50, 4.0, width() - 110.0), std::min(edgePosition, inward) + 10, 110, 24), label
      );
  }
}

double EdgeMarkers::coordinate(const QPointF &pos) const
{
  return (vertical() ? pos.y() / (height() - 1) : pos.x() / (width() - 1)) * 100;
}

void EdgeMarkers::moveMarker(double position)
{
  if (m_selected == 0)
    m_range.start = std::clamp(position, 0.0, m_range.end - kMinimumSpan);
  else
    m_range.end = std::clamp(position, m_range.start + kMinimumSpan, 100.0);
  update();
  Q_EMIT rangeChanged();
}

void EdgeMarkers::mousePressEvent(QMouseEvent *e)
{
  if (e->button() != Qt::LeftButton)
    return;
  const double pos = coordinate(e->position());
  m_selected = std::abs(pos - m_range.start) <= std::abs(pos - m_range.end) ? 0 : 1;
  const double current = m_selected == 0 ? m_range.start : m_range.end;
  const double distance = std::abs(pos - current) * (vertical() ? height() - 1 : width() - 1) / 100;
  if (distance > 22)
    return;
  m_dragging = true;
  setFocus();
  grabMouse();
  update();
}
void EdgeMarkers::mouseMoveEvent(QMouseEvent *e)
{
  if (m_dragging)
    moveMarker(coordinate(e->position()));
}
void EdgeMarkers::mouseReleaseEvent(QMouseEvent *)
{
  if (m_dragging) {
    m_dragging = false;
    releaseMouse();
  }
}
void EdgeMarkers::keyPressEvent(QKeyEvent *e)
{
  if (e->key() == Qt::Key_Escape && m_overlay) {
    close();
    return;
  }
  if (e->key() == Qt::Key_Space) {
    m_selected = 1 - m_selected;
    update();
    return;
  }
  const int delta = e->key() == Qt::Key_Up || e->key() == Qt::Key_Left      ? -1
                    : e->key() == Qt::Key_Down || e->key() == Qt::Key_Right ? 1
                                                                            : 0;
  if (delta) {
    const double step = 100.0 / ((vertical() ? height() : width()) - 1);
    moveMarker(
        (m_selected == 0 ? m_range.start : m_range.end) +
        delta * step * (e->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1)
    );
  } else
    QWidget::keyPressEvent(e);
}
void EdgeMarkers::closeEvent(QCloseEvent *e)
{
  Q_EMIT finished();
  QWidget::closeEvent(e);
}

EdgeCalibrationDialog::EdgeCalibrationDialog(Link link, CoreProcess *core, QWidget *parent)
    : QDialog(parent),
      m_link(std::move(link)),
      m_core(core)
{
  setWindowTitle(tr("Edge calibration"));
  resize(800, 650);
  auto *layout = new QVBoxLayout(this);
  auto *intro = new QLabel(
      m_link.edge == "left" || m_link.edge == "right"
          ? tr("Align the blue markers, then the orange markers, at the same physical height on both screens.")
          : tr("Align the blue markers, then the orange markers, at the same physical horizontal position on both "
               "screens.")
  );
  intro->setWordWrap(true);
  layout->addWidget(intro);
  m_mode = new QComboBox(this);
  m_mode->addItem(tr("Calibrated region only"));
  m_mode->addItem(tr("Entire edge (proportional)"));
  m_mode->setCurrentIndex(m_link.fullEdge ? 1 : 0);
  layout->addWidget(m_mode);
  auto *preview =
      new QBoxLayout(m_link.edge == "up" || m_link.edge == "down" ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
  m_local = new EdgeMarkers(m_link.source, m_link.edge, false, this);
  m_remote = new EdgeMarkers(m_link.target, opposite(m_link.edge), false, this);
  const bool remoteFirst = m_link.edge == "left" || m_link.edge == "up";
  preview->addWidget(remoteFirst ? m_remote : m_local);
  preview->addWidget(remoteFirst ? m_local : m_remote);
  layout->addLayout(preview, 1);
  auto *numbers = new QFormLayout;
  const QString names[] = {
      tr("This computer — blue"), tr("This computer — orange"), tr("Other computer — blue"),
      tr("Other computer — orange")
  };
  for (int i = 0; i < 4; ++i) {
    m_values[i] = new QDoubleSpinBox(this);
    m_values[i]->setRange(0, 100);
    m_values[i]->setDecimals(4);
    m_values[i]->setSuffix(" %");
    m_values[i]->setSingleStep(0.1);
    m_values[i]->setAccessibleName(names[i]);
    numbers->addRow(names[i], m_values[i]);
    connect(m_values[i], &QDoubleSpinBox::valueChanged, this, [this, i](double value) {
      auto &range = i < 2 ? m_link.local : m_link.remote;
      if (i % 2 == 0)
        range.start = std::clamp(value, 0.0, range.end - kMinimumSpan);
      else
        range.end = std::clamp(value, range.start + kMinimumSpan, 100.0);
      refresh();
      send("update");
    });
  }
  layout->addLayout(numbers);
  m_status = new QLabel(tr("Green marks the crossing area. Full-edge mode keeps all four calibration positions."));
  m_status->setWordWrap(true);
  layout->addWidget(m_status);
  auto *buttons = new QHBoxLayout;
  m_start = new QPushButton(tr("Show markers on both computers"), this);
  m_start->setEnabled(core != nullptr);
  auto *local = new QPushButton(tr("Preview on this screen"), this);
  buttons->addWidget(m_start);
  buttons->addWidget(local);
  layout->addLayout(buttons);
  auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  layout->addWidget(box);
  connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(this, &QDialog::finished, this, &EdgeCalibrationDialog::stopSession);
  connect(local, &QPushButton::clicked, this, &EdgeCalibrationDialog::showLocalMarkers);
  connect(m_start, &QPushButton::clicked, this, &EdgeCalibrationDialog::startSession);
  connect(m_mode, &QComboBox::currentIndexChanged, this, [this](int i) {
    m_link.fullEdge = i == 1;
    refresh();
    send("update");
  });
  connect(m_local, &EdgeMarkers::rangeChanged, this, [this] {
    m_link.local = m_local->range();
    refresh();
  });
  connect(m_remote, &EdgeMarkers::rangeChanged, this, [this] {
    m_link.remote = m_remote->range();
    refresh();
    send("update");
  });
  if (core) {
    connect(core, &CoreProcess::calibrationReceived, this, &EdgeCalibrationDialog::receive);
    connect(core, &CoreProcess::connectionStateChanged, this, [this] { stopSession(); });
    connect(core, &QObject::destroyed, this, &EdgeCalibrationDialog::stopSession);
  }
  connect(qGuiApp, &QGuiApplication::screenAdded, this, [this] { stopSession(); });
  connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this] { stopSession(); });
  m_heartbeat.setInterval(2000);
  connect(&m_heartbeat, &QTimer::timeout, this, [this] { send("ping"); });
  m_replyTimeout.setSingleShot(true);
  m_replyTimeout.setInterval(8000);
  connect(&m_replyTimeout, &QTimer::timeout, this, [this] {
    stopSession();
    m_status->setText(tr("The other computer did not respond. Run this Deskflow build on both computers."));
  });
  refresh();
}

EdgeCalibrationDialog::~EdgeCalibrationDialog()
{
  stopSession();
}
void EdgeCalibrationDialog::refresh()
{
  m_local->setRange(m_link.local);
  m_remote->setRange(m_link.remote);
  m_local->setFullEdge(m_link.fullEdge);
  m_remote->setFullEdge(m_link.fullEdge);
  if (m_overlay) {
    m_overlay->setRange(m_link.local);
    m_overlay->setFullEdge(m_link.fullEdge);
  }
  const double values[] = {m_link.local.start, m_link.local.end, m_link.remote.start, m_link.remote.end};
  for (int i = 0; i < 4; ++i) {
    const QSignalBlocker blocker(m_values[i]);
    m_values[i]->setValue(values[i]);
  }
}
bool EdgeCalibrationDialog::send(const QString &action)
{
  if (m_core && !m_session.isEmpty())
    return m_core->sendCalibration(
        m_link.target, {{"action", action},
                        {"session", m_session},
                        {"edge", opposite(m_link.edge)},
                        {"range", m_link.remote.json()},
                        {"fullEdge", m_link.fullEdge}}
    );
  return false;
}
void EdgeCalibrationDialog::showLocalMarkers()
{
  if (m_overlay) {
    m_overlay->raise();
    return;
  }
  if (QGuiApplication::screens().size() != 1) {
    m_status->setText(
        tr("Live markers currently require one active monitor per computer. Use the preview and percentages for a "
           "virtual desktop.")
    );
    return;
  }
  // The overlay must belong to this modal dialog or Qt blocks its input.
  m_overlay = new EdgeMarkers(m_link.source, m_link.edge, true, this);
  m_overlay->setRange(m_link.local);
  m_overlay->setFullEdge(m_link.fullEdge);
  connect(m_overlay, &EdgeMarkers::rangeChanged, this, [this] {
    m_link.local = m_overlay->range();
    refresh();
  });
  connect(m_overlay, &EdgeMarkers::finished, this, [this] {
    m_overlay = nullptr;
    stopSession();
    m_status->setText(tr("Calibration finished. Review the ranges and save."));
  });
  connect(QGuiApplication::primaryScreen(), &QScreen::geometryChanged, m_overlay, &QWidget::close);
  m_overlay->setGeometry(QGuiApplication::primaryScreen()->geometry());
  m_overlay->showFullScreen();
  m_overlay->activateWindow();
  m_overlay->setFocus();
}
void EdgeCalibrationDialog::startSession()
{
  stopSession();
  if (!m_core || QGuiApplication::screens().size() != 1) {
    showLocalMarkers();
    return;
  }
  m_session = QUuid::createUuid().toString(QUuid::WithoutBraces);
  m_start->setEnabled(false);
  m_status->setText(tr("Waiting for the other computer…"));
  if (!send("start")) {
    stopSession();
    m_status->setText(tr("Start Deskflow and connect the other computer before showing live markers."));
    return;
  }
  m_replyTimeout.start();
}
void EdgeCalibrationDialog::stopSession()
{
  send("stop");
  m_session.clear();
  m_heartbeat.stop();
  m_replyTimeout.stop();
  m_start->setEnabled(m_core != nullptr);
  if (m_overlay) {
    auto overlay = m_overlay;
    m_overlay = nullptr;
    disconnect(overlay, &EdgeMarkers::finished, this, nullptr);
    overlay->close();
  }
}
void EdgeCalibrationDialog::receive(const QString &peer, const QJsonObject &message)
{
  if (m_session.isEmpty() || peer != m_link.target || message.value("session").toString() != m_session)
    return;
  const auto action = message.value("action").toString();
  if (action == "ready") {
    m_replyTimeout.start();
    m_heartbeat.start();
    showLocalMarkers();
    m_status->setText(tr("Both screens are showing markers. Finish with Esc, then save the server configuration."));
  } else if (action == "pong") {
    m_replyTimeout.start();
  } else if (action == "anchors") {
    const auto range = Range::fromJson(message.value("range").toObject());
    if (range.valid()) {
      m_link.remote = range;
      refresh();
    }
  } else if (action == "stop" || action == "unavailable") {
    stopSession();
    m_status->setText(
        action == "unavailable" ? tr("The other computer needs this Deskflow build and an open GUI.")
                                : tr("Calibration finished. Review the ranges and save.")
    );
  }
}

RemoteEdgeCalibration::RemoteEdgeCalibration(CoreProcess *core, QObject *parent) : QObject(parent), m_core(core)
{
  m_timeout.setSingleShot(true);
  m_timeout.setInterval(10000);
  connect(&m_timeout, &QTimer::timeout, this, [this] { closeSession(true); });
  connect(core, &CoreProcess::calibrationReceived, this, [this](const QString &, const QJsonObject &message) {
    if (m_core->mode() == Settings::CoreMode::Client)
      receive(message);
  });
  connect(core, &CoreProcess::connectionStateChanged, this, [this] { closeSession(false); });
  connect(core, &QObject::destroyed, this, [this] { closeSession(false); });
  connect(qGuiApp, &QGuiApplication::screenAdded, this, [this] { closeSession(true); });
  connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this] { closeSession(true); });
}
RemoteEdgeCalibration::~RemoteEdgeCalibration()
{
  closeSession(true);
}

void RemoteEdgeCalibration::reply(const QString &action)
{
  if (!m_core)
    return;
  QJsonObject message{{"action", action}, {"session", m_session}};
  if (m_overlay)
    message.insert("range", m_overlay->range().json());
  m_core->sendCalibration({}, message);
}
void RemoteEdgeCalibration::closeSession(bool notify)
{
  if (notify && !m_session.isEmpty())
    reply("stop");
  m_session.clear();
  m_timeout.stop();
  if (m_overlay) {
    auto overlay = m_overlay;
    m_overlay = nullptr;
    disconnect(overlay, &EdgeMarkers::finished, this, nullptr);
    overlay->close();
  }
}
void RemoteEdgeCalibration::receive(const QJsonObject &message)
{
  const auto action = message.value("action").toString();
  const auto session = message.value("session").toString();
  if (session.isEmpty() || session.size() > 64)
    return;
  if (action == "start" && m_session.isEmpty()) {
    const auto range = Range::fromJson(message.value("range").toObject());
    const auto edge = message.value("edge").toString();
    if (!range.valid() || opposite(edge).isEmpty())
      return;
    m_session = session;
    if (QGuiApplication::screens().size() != 1) {
      reply("unavailable");
      m_session.clear();
      return;
    }
    m_overlay = new EdgeMarkers(Settings::value(Settings::Core::ComputerName).toString(), edge, true);
    m_overlay->setRange(range);
    m_overlay->setFullEdge(message.value("fullEdge").toBool(true));
    connect(m_overlay, &EdgeMarkers::rangeChanged, this, [this] { reply("anchors"); });
    connect(m_overlay, &EdgeMarkers::finished, this, [this] {
      m_overlay = nullptr;
      closeSession(true);
    });
    connect(QGuiApplication::primaryScreen(), &QScreen::geometryChanged, m_overlay, &QWidget::close);
    m_overlay->setGeometry(QGuiApplication::primaryScreen()->geometry());
    m_overlay->showFullScreen();
    m_overlay->activateWindow();
    m_overlay->setFocus();
    m_timeout.start();
    reply("ready");
    return;
  }
  if (m_session != session || !m_overlay)
    return;
  if (action == "stop") {
    closeSession(false);
    return;
  }
  if (action == "ping") {
    m_timeout.start();
    reply("pong");
  }
  if (action == "update") {
    m_overlay->setRange(Range::fromJson(message.value("range").toObject()));
    m_overlay->setFullEdge(message.value("fullEdge").toBool(true));
  }
}
