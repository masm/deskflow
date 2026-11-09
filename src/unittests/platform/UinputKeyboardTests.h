/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTest>

class UinputKeyboardTests : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void initTestCase();
  void isEnabled_envVar();
  void isSupportedKey_keyboardOnly();
  void key_down_writesKeyAndSyn();
  void key_up_writesReleaseAndSyn();
  void key_unsupported_writesNothing();
  void releaseAll_onlyHeldKeys_singleSyn();
  void releaseAll_nothingHeld_writesNothing();
  void destructor_releasesHeldKeys();

private:
  Arch m_arch;
  Log m_log;
};
