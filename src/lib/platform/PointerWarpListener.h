/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <cstdint>
#include <functional>

#include <gio/gio.h>

namespace deskflow {

/**
 * Hears where a GNOME Shell extension has moved the pointer.
 *
 * A Wayland client cannot read the pointer's position. The server keeps its own
 * and sends absolute positions, so unless it learns of the jump, the next
 * movement takes the pointer back. An extension that moves the pointer emits
 * the signal org.paperwm.Pointer.Warped (ii) with the new position. Only the
 * Shell's own signals count.
 */
class PointerWarpListener
{
public:
  using Callback = std::function<void(int32_t x, int32_t y)>;

  /// The callback runs in the thread that iterates the default GLib context.
  /// Stop that thread before destroying the listener.
  explicit PointerWarpListener(Callback callback);
  ~PointerWarpListener();
  PointerWarpListener(const PointerWarpListener &) = delete;
  PointerWarpListener &operator=(const PointerWarpListener &) = delete;

private:
  void subscribe();
  static void handleSignal(
      GDBusConnection *connection, const gchar *sender, const gchar *path, const gchar *interface, const gchar *signal,
      GVariant *parameters, gpointer data
  );

  Callback m_callback;
  GDBusConnection *m_connection = nullptr;
  guint m_idle = 0;
  guint m_subscription = 0;
};

} // namespace deskflow
