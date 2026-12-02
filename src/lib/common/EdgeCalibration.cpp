/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "EdgeCalibration.h"

#include <QJsonDocument>

namespace deskflow::calibration {

QString encode(const QJsonObject &object)
{
  const auto encoded = QJsonDocument(object)
                           .toJson(QJsonDocument::Compact)
                           .toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
  return encoded.size() <= kMaxEncodedEnvelopeSize ? QString::fromLatin1(encoded) : QString();
}

QJsonObject decode(const QString &encoded)
{
  if (encoded.size() > kMaxEncodedEnvelopeSize)
    return {};
  return QJsonDocument::fromJson(
             QByteArray::fromBase64(
                 encoded.toLatin1(), QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors
             )
  )
      .object();
}

QString Link::text(bool reverse) const
{
  const auto side = reverse ? opposite(edge) : edge;
  const auto name = reverse ? source : target;
  if (fullEdge)
    return QStringLiteral("%1 = %2").arg(side, name);
  const auto from = reverse ? remote : local;
  const auto to = reverse ? local : remote;
  return QStringLiteral("%1(%2,%3) = %4(%5,%6)")
      .arg(
          side, QString::number(from.start, 'f', 4), QString::number(from.end, 'f', 4), name,
          QString::number(to.start, 'f', 4), QString::number(to.end, 'f', 4)
      );
}

QJsonObject Link::json() const
{
  return {{"source", source},      {"target", target},        {"edge", edge},
          {"local", local.json()}, {"remote", remote.json()}, {"fullEdge", fullEdge}};
}

Link Link::fromJson(const QJsonObject &o)
{
  return {
      o.value("source").toString(),
      o.value("target").toString(),
      o.value("edge").toString(),
      Range::fromJson(o.value("local").toObject()),
      Range::fromJson(o.value("remote").toObject()),
      o.value("fullEdge").toBool(true)
  };
}

} // namespace deskflow::calibration
