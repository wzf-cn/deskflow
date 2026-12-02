/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */
#pragma once

#include "common/EdgeCalibration.h"
#include <QDialog>
#include <QPointer>
#include <QTimer>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
namespace deskflow::gui {
class CoreProcess;
}

class EdgeMarkers : public QWidget
{
  Q_OBJECT
public:
  EdgeMarkers(const QString &name, const QString &edge, bool overlay, QWidget *parent = nullptr);
  void setRange(deskflow::calibration::Range range);
  void setFullEdge(bool full);
  deskflow::calibration::Range range() const
  {
    return m_range;
  }
Q_SIGNALS:
  void rangeChanged();
  void finished();

protected:
  void paintEvent(QPaintEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void mouseReleaseEvent(QMouseEvent *) override;
  void keyPressEvent(QKeyEvent *) override;
  void closeEvent(QCloseEvent *) override;

private:
  bool vertical() const;
  double coordinate(const QPointF &) const;
  void moveMarker(double position);
  QString m_name;
  QString m_edge;
  deskflow::calibration::Range m_range;
  bool m_full = true;
  bool m_overlay = false;
  int m_selected = 0;
  bool m_dragging = false;
};

class EdgeCalibrationDialog : public QDialog
{
  Q_OBJECT
public:
  EdgeCalibrationDialog(deskflow::calibration::Link link, deskflow::gui::CoreProcess *core, QWidget *parent = nullptr);
  ~EdgeCalibrationDialog() override;
  deskflow::calibration::Link value() const
  {
    return m_link;
  }

private:
  void refresh();
  void startSession();
  void stopSession();
  void showLocalMarkers();
  bool send(const QString &action);
  void receive(const QString &peer, const QJsonObject &message);
  deskflow::calibration::Link m_link;
  QPointer<deskflow::gui::CoreProcess> m_core;
  EdgeMarkers *m_local;
  EdgeMarkers *m_remote;
  QPointer<EdgeMarkers> m_overlay;
  QComboBox *m_mode;
  QDoubleSpinBox *m_values[4];
  QLabel *m_status;
  QPushButton *m_start;
  QString m_session;
  QTimer m_heartbeat;
  QTimer m_replyTimeout;
};

// Client-side overlay lifetime follows the existing core connection and a short heartbeat lease.
class RemoteEdgeCalibration : public QObject
{
  Q_OBJECT
public:
  RemoteEdgeCalibration(deskflow::gui::CoreProcess *core, QObject *parent);
  ~RemoteEdgeCalibration() override;

private:
  void receive(const QJsonObject &message);
  void closeSession(bool notify);
  void reply(const QString &action);
  QPointer<deskflow::gui::CoreProcess> m_core;
  QPointer<EdgeMarkers> m_overlay;
  QString m_session;
  QTimer m_timeout;
};
