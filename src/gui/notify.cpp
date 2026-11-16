/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "gui/notify.hpp"

#include <wx/notifmsg.h>
#include <wx/utils.h>

void show_desktop_notification(const wxString &title, const wxString &message) {
    wxNotificationMessage note(title, message);
    note.SetFlags(wxICON_INFORMATION);
    /* Non-blocking; timeout is server-defined when 0. */
    note.Show(0);
}
