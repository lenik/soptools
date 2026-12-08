/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "gui/notify.hpp"

#include <gio/gio.h>

#include <string>

namespace {

guint32 g_replaces_id = 0;

} /* namespace */

bool show_desktop_notification(const wxString &title, const wxString &message) {
    const std::string summary = title.utf8_str().data() ? std::string(title.utf8_str().data()) : "";
    const std::string body =
        message.utf8_str().data() ? std::string(message.utf8_str().data()) : "";

    GError *err = nullptr;
    GDBusConnection *conn = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &err);
    if (!conn) {
        if (err) {
            g_error_free(err);
        }
        return false;
    }

    GVariantBuilder hints;
    g_variant_builder_init(&hints, G_VARIANT_TYPE("a{sv}"));
    /* Normal urgency — critical can present/raise the sending app on some DEs. */
    g_variant_builder_add(&hints, "{sv}", "urgency", g_variant_new_byte(1));
    g_variant_builder_add(&hints, "{sv}", "transient", g_variant_new_boolean(TRUE));

    GVariant *ret = g_dbus_connection_call_sync(
        conn, "org.freedesktop.Notifications", "/org/freedesktop/Notifications",
        "org.freedesktop.Notifications", "Notify",
        g_variant_new("(susssasa{sv}i)", "sopwin", g_replaces_id, "", summary.c_str(),
                      body.c_str(), nullptr, &hints, 8000),
        G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, -1, nullptr, &err);

    bool ok = false;
    if (ret) {
        g_variant_get(ret, "(u)", &g_replaces_id);
        g_variant_unref(ret);
        ok = true;
    }
    if (err) {
        g_error_free(err);
        ok = false;
    }
    g_object_unref(conn);
    return ok;
}
