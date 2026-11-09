/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "UinputKeyboardTests.h"

#include "platform/UinputKeyboard.h"

#include <cstdlib>
#include <fcntl.h>
#include <linux/input.h>
#include <unistd.h>
#include <vector>

using deskflow::UinputKeyboard;

namespace {

// A pipe stands in for /dev/uinput: the keyboard writes input_events to the
// write end (owned by the keyboard), the test reads them from the read end.
struct Pipe
{
  int readFd = -1;
  int writeFd = -1;

  Pipe()
  {
    int fds[2];
    if (pipe2(fds, O_NONBLOCK | O_CLOEXEC) == 0) {
      readFd = fds[0];
      writeFd = fds[1];
    }
  }

  ~Pipe()
  {
    if (readFd >= 0)
      close(readFd);
  }

  std::vector<input_event> drain() const
  {
    std::vector<input_event> events;
    input_event event{};
    while (read(readFd, &event, sizeof(event)) == sizeof(event))
      events.push_back(event);
    return events;
  }
};

bool isEvent(const input_event &event, int type, int code, int value)
{
  return event.type == type && event.code == code && event.value == value;
}

} // namespace

void UinputKeyboardTests::initTestCase()
{
  m_arch.init();
  m_log.setFilter(LogLevel::Level::Verbose);
}

void UinputKeyboardTests::isEnabled_envVar()
{
  unsetenv(UinputKeyboard::s_envVar);
  QVERIFY(!UinputKeyboard::isEnabled());
  setenv(UinputKeyboard::s_envVar, "0", 1);
  QVERIFY(!UinputKeyboard::isEnabled());
  setenv(UinputKeyboard::s_envVar, "1", 1);
  QVERIFY(UinputKeyboard::isEnabled());
  unsetenv(UinputKeyboard::s_envVar);
}

void UinputKeyboardTests::isSupportedKey_keyboardOnly()
{
  QVERIFY(!UinputKeyboard::isSupportedKey(KEY_RESERVED));
  QVERIFY(UinputKeyboard::isSupportedKey(KEY_ESC));
  QVERIFY(UinputKeyboard::isSupportedKey(KEY_A));
  QVERIFY(UinputKeyboard::isSupportedKey(KEY_LEFTSHIFT));
  QVERIFY(UinputKeyboard::isSupportedKey(KEY_LEFTMETA));
  QVERIFY(UinputKeyboard::isSupportedKey(KEY_MICMUTE));
  QVERIFY(UinputKeyboard::isSupportedKey(KEY_OK));
  QVERIFY(!UinputKeyboard::isSupportedKey(BTN_LEFT));
  QVERIFY(!UinputKeyboard::isSupportedKey(BTN_JOYSTICK));
  QVERIFY(!UinputKeyboard::isSupportedKey(BTN_DPAD_UP));
  QVERIFY(!UinputKeyboard::isSupportedKey(BTN_TRIGGER_HAPPY));
  QVERIFY(!UinputKeyboard::isSupportedKey(KEY_MAX + 1));
}

void UinputKeyboardTests::key_down_writesKeyAndSyn()
{
  Pipe pipe;
  QVERIFY(pipe.writeFd >= 0);
  UinputKeyboard keyboard(pipe.writeFd, false);

  QVERIFY(keyboard.key(KEY_A, true));

  const auto events = pipe.drain();
  QCOMPARE(events.size(), 2u);
  QVERIFY(isEvent(events[0], EV_KEY, KEY_A, 1));
  QVERIFY(isEvent(events[1], EV_SYN, SYN_REPORT, 0));
  QVERIFY(keyboard.anyPressed());
}

void UinputKeyboardTests::key_up_writesReleaseAndSyn()
{
  Pipe pipe;
  UinputKeyboard keyboard(pipe.writeFd, false);

  keyboard.key(KEY_LEFTCTRL, true);
  pipe.drain();
  QVERIFY(keyboard.key(KEY_LEFTCTRL, false));

  const auto events = pipe.drain();
  QCOMPARE(events.size(), 2u);
  QVERIFY(isEvent(events[0], EV_KEY, KEY_LEFTCTRL, 0));
  QVERIFY(isEvent(events[1], EV_SYN, SYN_REPORT, 0));
  QVERIFY(!keyboard.anyPressed());
}

void UinputKeyboardTests::key_unsupported_writesNothing()
{
  Pipe pipe;
  UinputKeyboard keyboard(pipe.writeFd, false);

  QVERIFY(!keyboard.key(BTN_LEFT, true));

  QVERIFY(pipe.drain().empty());
  QVERIFY(!keyboard.anyPressed());
}

void UinputKeyboardTests::releaseAll_onlyHeldKeys_singleSyn()
{
  Pipe pipe;
  UinputKeyboard keyboard(pipe.writeFd, false);

  keyboard.key(KEY_LEFTSHIFT, true);
  keyboard.key(KEY_LEFTMETA, true);
  keyboard.key(KEY_B, true);
  keyboard.key(KEY_B, false);
  pipe.drain();

  keyboard.releaseAll();

  const auto events = pipe.drain();
  QCOMPARE(events.size(), 3u);
  QVERIFY(isEvent(events[0], EV_KEY, KEY_LEFTSHIFT, 0));
  QVERIFY(isEvent(events[1], EV_KEY, KEY_LEFTMETA, 0));
  QVERIFY(isEvent(events[2], EV_SYN, SYN_REPORT, 0));
  QVERIFY(!keyboard.anyPressed());
}

void UinputKeyboardTests::releaseAll_nothingHeld_writesNothing()
{
  Pipe pipe;
  UinputKeyboard keyboard(pipe.writeFd, false);

  keyboard.releaseAll();

  QVERIFY(pipe.drain().empty());
}

void UinputKeyboardTests::destructor_releasesHeldKeys()
{
  Pipe pipe;
  {
    UinputKeyboard keyboard(pipe.writeFd, false);
    keyboard.key(KEY_RIGHTALT, true);
    pipe.drain();
  }

  const auto events = pipe.drain();
  QCOMPARE(events.size(), 2u);
  QVERIFY(isEvent(events[0], EV_KEY, KEY_RIGHTALT, 0));
  QVERIFY(isEvent(events[1], EV_SYN, SYN_REPORT, 0));
}

QTEST_MAIN(UinputKeyboardTests)
