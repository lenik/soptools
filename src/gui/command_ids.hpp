#ifndef GUI_COMMAND_IDS_HPP
#define GUI_COMMAND_IDS_HPP

#include <wx/defs.h>

constexpr int ID_BACK = wxID_HIGHEST + 1;
constexpr int ID_MAKE = wxID_HIGHEST + 2;
constexpr int ID_EXECUTE = wxID_HIGHEST + 3;
constexpr int ID_SHOW_LOG = wxID_HIGHEST + 7;
constexpr int ID_SHOW_GRAPH = wxID_HIGHEST + 8;
constexpr int ID_DESIGN_MODE = wxID_HIGHEST + 9;
constexpr int ID_REVEAL_HIDDEN = wxID_HIGHEST + 10;
constexpr int ID_PAUSE = wxID_HIGHEST + 11;
constexpr int ID_START_RESUME = wxID_HIGHEST + 12;
constexpr int ID_COPY = wxID_HIGHEST + 13;
constexpr int ID_OPEN_PROJECT = wxID_HIGHEST + 14;
constexpr int ID_SAVE_PROJECT = wxID_HIGHEST + 15;
constexpr int ID_REVERT_PROJECT = wxID_HIGHEST + 16;
constexpr int ID_LOAD_SOP = wxID_HIGHEST + 17;
constexpr int ID_HELP_SHORTCUTS = wxID_HIGHEST + 18;
constexpr int ID_HELP_LICENSE = wxID_HIGHEST + 19;
constexpr int ID_HELP_ABOUT = wxID_HIGHEST + 20;
constexpr int ID_HELP_LEGENDS = wxID_HIGHEST + 32;
constexpr int ID_VARIANT_DEFAULT = wxID_HIGHEST + 21;
constexpr int ID_VARIANT_ZH_CN = wxID_HIGHEST + 22;
constexpr int ID_VARIANT_JA = wxID_HIGHEST + 23;
constexpr int ID_VARIANT_SIMPLE = wxID_HIGHEST + 33;
constexpr int ID_STOP = wxID_HIGHEST + 24;
constexpr int ID_BATCH_MODE = wxID_HIGHEST + 25;
constexpr int ID_HOTKEY_BACK = wxID_HIGHEST + 26;
constexpr int ID_HOTKEY_MAKE = wxID_HIGHEST + 27;
constexpr int ID_HOTKEY_HOME = wxID_HIGHEST + 34;
constexpr int ID_RESET_PROCESS = wxID_HIGHEST + 35;
constexpr int ID_CONFIG_RESET = wxID_HIGHEST + 28;
constexpr int ID_SHOW_EXCLUDED = wxID_HIGHEST + 29;
constexpr int ID_SHOW_IGNORED = wxID_HIGHEST + 30;
constexpr int ID_COPY_TITLE_ONLY = wxID_HIGHEST + 31;
/* Config enum group cycle: ID_CONFIG_ENUM_CYCLE_BASE + enum_index (Ctrl+digit). */
constexpr int ID_CONFIG_ENUM_CYCLE_BASE = wxID_HIGHEST + 160;
constexpr int ID_CONFIG_ENUM_CYCLE_COUNT = 32;
/* Dynamic Config menu: ID_CONFIG_ENUM_BASE + enum_index * 64 + value_index */
constexpr int ID_CONFIG_ENUM_BASE = wxID_HIGHEST + 200;
constexpr int ID_CONFIG_ENUM_STRIDE = 64;
constexpr int ID_CONFIG_BIT_BASE = wxID_HIGHEST + 2000;

#endif /* GUI_COMMAND_IDS_HPP */
