/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/PointerWarpListener.h"

#include "base/Log.h"

#include <utility>

namespace deskflow {

PointerWarpListener::PointerWarpListener(Callback callback) : m_callback{std::move(callback)}
{
  // GDBus calls back in the subscribing thread's context, and Qt gives its
  // threads one of their own. So subscribe from the thread that runs GLib's.
  m_idle = g_idle_add(
      [](gpointer data) -> gboolean {
        static_cast<PointerWarpListener *>(data)->subscribe();
        return G_SOURCE_REMOVE;
      },
      this
  );
}

void PointerWarpListener::subscribe()
{
  m_idle = 0;
  g_autoptr(GError) error = nullptr;
  m_connection = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &error);
  if (!m_connection) {
    LOG_WARN("cannot hear pointer warps, no session bus: %s", error->message);
    return;
  }
  m_subscription = g_dbus_connection_signal_subscribe(
      m_connection, "org.gnome.Shell", "org.paperwm.Pointer", "Warped", "/org/paperwm/Pointer", nullptr,
      G_DBUS_SIGNAL_FLAGS_NONE, handleSignal, this, nullptr
  );
}

PointerWarpListener::~PointerWarpListener()
{
  if (m_idle)
    g_source_remove(m_idle);
  if (m_subscription)
    g_dbus_connection_signal_unsubscribe(m_connection, m_subscription);
  g_clear_object(&m_connection);
}

void PointerWarpListener::handleSignal(
    GDBusConnection *, const gchar *, const gchar *, const gchar *, const gchar *, GVariant *parameters, gpointer data
)
{
  if (!g_variant_is_of_type(parameters, G_VARIANT_TYPE("(ii)"))) {
    LOG_WARN("ignoring a pointer warp of type %s", g_variant_get_type_string(parameters));
    return;
  }
  gint32 x = 0;
  gint32 y = 0;
  g_variant_get(parameters, "(ii)", &x, &y);
  static_cast<PointerWarpListener *>(data)->m_callback(x, y);
}

} // namespace deskflow
