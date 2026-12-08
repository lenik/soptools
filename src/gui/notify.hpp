#ifndef GUI_NOTIFY_HPP
#define GUI_NOTIFY_HPP

#include <wx/string.h>

/* Desktop toast via org.freedesktop.Notifications (session D-Bus).
 * Returns false if the bus call failed. */
bool show_desktop_notification(const wxString &title, const wxString &message);

#endif /* GUI_NOTIFY_HPP */
