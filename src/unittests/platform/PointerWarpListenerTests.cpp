/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "PointerWarpListenerTests.h"

#include "platform/PointerWarpListener.h"

#include <utility>
#include <vector>

using deskflow::PointerWarpListener;
using Warps = std::vector<std::pair<int32_t, int32_t>>;

namespace {

GTestDBus *s_bus = nullptr;
GDBusConnection *s_shell = nullptr;
GDBusConnection *s_other = nullptr;

GDBusConnection *connectToBus()
{
  return g_dbus_connection_new_for_address_sync(
      g_test_dbus_get_bus_address(s_bus),
      static_cast<GDBusConnectionFlags>(
          G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT | G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION
      ),
      nullptr, nullptr, nullptr
  );
}

void emitWarp(GDBusConnection *from, GVariant *parameters)
{
  g_dbus_connection_emit_signal(
      from, nullptr, "/org/paperwm/Pointer", "org.paperwm.Pointer", "Warped", parameters, nullptr
  );
  g_dbus_connection_flush_sync(from, nullptr, nullptr);
}

// The portal's thread does this in the client.
void iterate(int milliseconds)
{
  const auto end = g_get_monotonic_time() + milliseconds * 1000;
  while (g_get_monotonic_time() < end) {
    if (!g_main_context_iteration(nullptr, false))
      g_usleep(1000);
  }
}

} // namespace

void PointerWarpListenerTests::initTestCase()
{
  m_arch.init();
  s_bus = g_test_dbus_new(G_TEST_DBUS_NONE);
  g_test_dbus_up(s_bus);
  s_shell = connectToBus();
  s_other = connectToBus();
  QVERIFY(s_shell && s_other);
  g_autoptr(GVariant) reply = g_dbus_connection_call_sync(
      s_shell, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "RequestName",
      g_variant_new("(su)", "org.gnome.Shell", 0), nullptr, G_DBUS_CALL_FLAGS_NONE, -1, nullptr, nullptr
  );
  QVERIFY(reply);
}

void PointerWarpListenerTests::cleanupTestCase()
{
  g_clear_object(&s_shell);
  g_clear_object(&s_other);
  g_test_dbus_stop(s_bus);
  g_clear_object(&s_bus);
}

void PointerWarpListenerTests::reportsShellsWarps()
{
  Warps warps;
  PointerWarpListener listener([&warps](int32_t x, int32_t y) { warps.emplace_back(x, y); });
  iterate(200);

  emitWarp(s_shell, g_variant_new("(ii)", 2880, 556));
  iterate(200);

  QCOMPARE(warps, (Warps{{2880, 556}}));
}

void PointerWarpListenerTests::ignoresOtherSendersAndTypes()
{
  Warps warps;
  PointerWarpListener listener([&warps](int32_t x, int32_t y) { warps.emplace_back(x, y); });
  iterate(200);

  emitWarp(s_other, g_variant_new("(ii)", 1, 2));
  emitWarp(s_shell, g_variant_new("(s)", "elsewhere"));
  emitWarp(s_shell, g_variant_new("(ii)", 3, 4));
  iterate(200);

  QCOMPARE(warps, (Warps{{3, 4}}));
}

void PointerWarpListenerTests::destroyedBeforeItSubscribes()
{
  Warps warps;
  {
    PointerWarpListener listener([&warps](int32_t x, int32_t y) { warps.emplace_back(x, y); });
  }
  iterate(200);
  emitWarp(s_shell, g_variant_new("(ii)", 5, 6));
  iterate(200);

  QVERIFY(warps.empty());
}

QTEST_MAIN(PointerWarpListenerTests)
