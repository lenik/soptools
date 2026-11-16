#ifndef GUI_NOTIFY_HPP
#define GUI_NOTIFY_HPP

#include <wx/string.h>

/* Desktop notification (libnotify via wxNotificationMessage on GTK). */
void show_desktop_notification(const wxString &title, const wxString &message);

#endif /* GUI_NOTIFY_HPP */
