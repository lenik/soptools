#ifndef GUI_X_CLIPBOARD_HPP
#define GUI_X_CLIPBOARD_HPP

#include <string>

/* Set CLIPBOARD via Xlib (ICCCM) — no external helper, no wx window focus.
 * Serves SelectionRequest from a background thread until replaced or cleared. */
bool x_clipboard_set_utf8(const std::string &utf8);

#endif /* GUI_X_CLIPBOARD_HPP */
