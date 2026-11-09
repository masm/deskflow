/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <bitset>
#include <cstdint>
#include <memory>

namespace deskflow {

//! Keyboard injection through a kernel uinput device
/*!
Used by EiComputer (client side) instead of the EI keyboard when the
environment variable DESKFLOW_UINPUT_KEYBOARD=1 is set, so that evdev
consumers (e.g. remappers such as xremap) see the keys. The EI keyboard is
still bound to receive the compositor's keymap; the keycodes are evdev codes.
*/
class UinputKeyboard
{
public:
  static constexpr const char *s_deviceName = "Deskflow keyboard";
  static constexpr const char *s_envVar = "DESKFLOW_UINPUT_KEYBOARD";
  static constexpr std::uint16_t s_vendor = 0x1209; // pid.codes (open source vendor id)
  static constexpr std::uint16_t s_product = 0xdf10;
  static constexpr std::uint32_t s_maxKey = 0x2ff; // KEY_MAX

  //! true if the environment variable opts in
  static bool isEnabled();

  //! Opens /dev/uinput and creates the device, nullptr on failure
  static std::unique_ptr<UinputKeyboard> create();

  //! Wraps an already set up fd; \p isDevice controls whether the destructor
  //! issues UI_DEV_DESTROY. Takes ownership of \p fd.
  UinputKeyboard(int fd, bool isDevice);
  ~UinputKeyboard();

  UinputKeyboard(const UinputKeyboard &) = delete;
  UinputKeyboard &operator=(const UinputKeyboard &) = delete;

  //! true if the device advertises \p keycode (evdev code)
  static bool isSupportedKey(std::uint32_t keycode);

  //! Writes EV_KEY + SYN_REPORT, returns false on unsupported key or write error
  bool key(std::uint32_t keycode, bool isDown);

  //! Releases every key still held (one SYN_REPORT at the end)
  void releaseAll();

  bool anyPressed() const
  {
    return m_pressed.any();
  }

private:
  bool writeEvent(std::uint16_t type, std::uint16_t code, std::int32_t value) const;

  int m_fd = -1;
  bool m_isDevice = false;
  std::bitset<s_maxKey + 1> m_pressed;
};

} // namespace deskflow
