/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "base/Event.h"
#include <QJsonObject>

class CalibrationEvent : public EventData
{
public:
  explicit CalibrationEvent(const QJsonObject &value) : message(value)
  {
  }
  QJsonObject message;
};
