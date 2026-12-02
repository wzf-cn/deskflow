/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QJsonObject>
#include <QString>
#include <cmath>

namespace deskflow::calibration {

inline constexpr double kMinimumSpan = 0.01;
inline constexpr int kMaxMessageSize = 4096;
inline constexpr int kMaxEncodedEnvelopeSize = 8192;

struct Range
{
  double start = 25;
  double end = 75;
  bool operator==(const Range &) const = default;
  bool valid() const
  {
    return std::isfinite(start) && std::isfinite(end) && start >= 0 && end <= 100 && end - start >= kMinimumSpan - 1e-9;
  }
  QJsonObject json() const
  {
    return {{"start", start}, {"end", end}};
  }
  static Range fromJson(const QJsonObject &o)
  {
    return {o.value("start").toDouble(-1), o.value("end").toDouble(-1)};
  }
};

inline QString opposite(const QString &edge)
{
  if (edge == "left")
    return "right";
  if (edge == "right")
    return "left";
  if (edge == "up")
    return "down";
  if (edge == "down")
    return "up";
  return {};
}

struct Link
{
  QString source;
  QString target;
  QString edge = "right";
  Range local;
  Range remote;
  bool fullEdge = true;
  bool operator==(const Link &) const = default;
  bool valid() const
  {
    return !source.isEmpty() && !target.isEmpty() && source != target && !opposite(edge).isEmpty() && local.valid() &&
           remote.valid();
  }
  QString text(bool reverse = false) const;
  QJsonObject json() const;
  static Link fromJson(const QJsonObject &o);
};

// Calibration messages use the existing connection. IPC uses unpadded Base64URL so '=' and line breaks
// cannot be confused with the local IPC framing.
QString encode(const QJsonObject &object);
QJsonObject decode(const QString &encoded);

} // namespace deskflow::calibration
