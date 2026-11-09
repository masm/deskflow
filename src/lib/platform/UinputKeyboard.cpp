/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/UinputKeyboard.h"

#include "base/Log.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>

static_assert(deskflow::UinputKeyboard::s_maxKey == KEY_MAX);

namespace deskflow {

bool UinputKeyboard::isEnabled()
{
  const char *value = std::getenv(s_envVar);
  return value != nullptr && std::strcmp(value, "1") == 0;
}

bool UinputKeyboard::isSupportedKey(std::uint32_t keycode)
{
  // Keyboard keys only: the button ranges (BTN_MISC..BTN_GEAR_UP, BTN_DPAD_*,
  // BTN_TRIGGER_HAPPY*) would make udev/libinput classify the device as a
  // mouse or joystick.
  if (keycode >= KEY_ESC && keycode < BTN_MISC)
    return true;
  if (keycode >= BTN_DPAD_UP && keycode <= BTN_DPAD_RIGHT)
    return false;
  return keycode >= KEY_OK && keycode < BTN_TRIGGER_HAPPY;
}

std::unique_ptr<UinputKeyboard> UinputKeyboard::create()
{
  const int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
  if (fd < 0) {
    LOG_ERR("uinput keyboard: failed to open /dev/uinput: %s", strerror(errno));
    return nullptr;
  }

  auto fail = [fd](const char *what) {
    LOG_ERR("uinput keyboard: %s failed: %s", what, strerror(errno));
    close(fd);
    return nullptr;
  };

  if (ioctl(fd, UI_SET_EVBIT, EV_KEY) < 0 || ioctl(fd, UI_SET_EVBIT, EV_SYN) < 0)
    return fail("UI_SET_EVBIT");

  for (std::uint32_t code = 0; code <= s_maxKey; ++code) {
    if (isSupportedKey(code) && ioctl(fd, UI_SET_KEYBIT, code) < 0)
      return fail("UI_SET_KEYBIT");
  }

  uinput_setup setup{};
  setup.id.bustype = BUS_VIRTUAL;
  setup.id.vendor = s_vendor;
  setup.id.product = s_product;
  setup.id.version = 1;
  std::strncpy(setup.name, s_deviceName, UINPUT_MAX_NAME_SIZE - 1);

  if (ioctl(fd, UI_DEV_SETUP, &setup) < 0)
    return fail("UI_DEV_SETUP");
  if (ioctl(fd, UI_DEV_CREATE) < 0)
    return fail("UI_DEV_CREATE");

  LOG_INFO("uinput keyboard: created device \"%s\"", s_deviceName);
  return std::make_unique<UinputKeyboard>(fd, true);
}

UinputKeyboard::UinputKeyboard(int fd, bool isDevice) : m_fd{fd}, m_isDevice{isDevice}
{
  // do nothing
}

UinputKeyboard::~UinputKeyboard()
{
  releaseAll();
  if (m_isDevice) {
    ioctl(m_fd, UI_DEV_DESTROY);
    LOG_DEBUG("uinput keyboard: destroyed device");
  }
  close(m_fd);
}

bool UinputKeyboard::writeEvent(std::uint16_t type, std::uint16_t code, std::int32_t value) const
{
  input_event event{};
  event.type = type;
  event.code = code;
  event.value = value;
  if (write(m_fd, &event, sizeof(event)) != static_cast<ssize_t>(sizeof(event))) {
    LOG_ERR("uinput keyboard: write failed: %s", strerror(errno));
    return false;
  }
  return true;
}

bool UinputKeyboard::key(std::uint32_t keycode, bool isDown)
{
  if (!isSupportedKey(keycode)) {
    LOG_WARN("uinput keyboard: unsupported keycode %u dropped", keycode);
    return false;
  }

  m_pressed.set(keycode, isDown);
  return writeEvent(EV_KEY, static_cast<std::uint16_t>(keycode), isDown ? 1 : 0) &&
         writeEvent(EV_SYN, SYN_REPORT, 0);
}

void UinputKeyboard::releaseAll()
{
  if (m_pressed.none())
    return;

  LOG_DEBUG("uinput keyboard: releasing %zu held keys", m_pressed.count());
  for (std::uint32_t code = 0; code <= s_maxKey; ++code) {
    if (m_pressed.test(code))
      writeEvent(EV_KEY, static_cast<std::uint16_t>(code), 0);
  }
  m_pressed.reset();
  writeEvent(EV_SYN, SYN_REPORT, 0);
}

} // namespace deskflow
