/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/EdgeCalibration.h"
#include "deskflow/DeskflowException.h"
#include "deskflow/ProtocolUtil.h"
#include "io/IStream.h"

#include <QJsonDocument>

namespace deskflow::calibration {

// Called after DCAL has been consumed from a PacketStreamFilter. Validate both
// the packet and its declared string length before allocating the JSON buffer.
inline QJsonObject readMessage(IStream *stream)
{
  const auto remaining = stream->getSize();
  if (remaining < 4 || remaining > kMaxMessageSize + 4)
    throw BadClientException("Invalid calibration packet size");
  uint32_t length = 0;
  if (!ProtocolUtil::readf(stream, "%4i", &length) || length != remaining - 4)
    throw BadClientException("Invalid calibration payload length");
  QByteArray bytes(static_cast<int>(length), Qt::Uninitialized);
  if (stream->read(bytes.data(), length) != length)
    throw BadClientException("Incomplete calibration payload");
  const auto message = QJsonDocument::fromJson(bytes).object();
  if (message.isEmpty())
    throw BadClientException("Invalid calibration JSON");
  return message;
}

} // namespace deskflow::calibration
