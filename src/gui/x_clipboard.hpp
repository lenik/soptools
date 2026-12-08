#ifndef GUI_X_CLIPBOARD_HPP
#define GUI_X_CLIPBOARD_HPP

#include <string>

/* Set CLIPBOARD (+ PRIMARY) via Xlib ICCCM owner thread — no external helper. */
bool x_clipboard_set_utf8(const std::string &utf8);

#endif /* GUI_X_CLIPBOARD_HPP */
