/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "gui/help_dialogs.hpp"
#include "gui/display_util.hpp"
#include "gui/graph_canvas_layout.hpp"
#include "gui/graph_style.hpp"
#include "gui/theme.hpp"

#include "config.h"

#include <wx/button.h>
#include <wx/dcmemory.h>
#include <wx/dialog.h>
#include <wx/graphics.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/statbmp.h>
#include <wx/statline.h>
#include <wx/stattext.h>
#include <wx/panel.h>

#include <algorithm>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace {

void TrimAsciiWs(std::string &s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) {
        s.pop_back();
    }
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) {
        ++i;
    }
    if (i > 0) {
        s.erase(0, i);
    }
}

/* Merge hard-wrapped license lines into soft-wrapping paragraphs (blank line
 * keeps a paragraph break). */
std::string SoftWrapLicenseText(const std::string &raw) {
    std::istringstream in(raw);
    std::string line;
    std::string out;
    std::string para;
    auto flush = [&]() {
        if (para.empty()) {
            return;
        }
        if (!out.empty()) {
            out += "\n\n";
        }
        out += para;
        para.clear();
    };
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        TrimAsciiWs(line);
        if (line.empty()) {
            flush();
            continue;
        }
        if (!para.empty()) {
            para += ' ';
        }
        para += line;
    }
    flush();
    return out;
}

constexpr int kLegendSwatch = 36;

wxBitmap LegendBlank(int w = kLegendSwatch, int h = kLegendSwatch) {
    wxBitmap bmp(w, h, 32);
    wxMemoryDC dc(bmp);
    dc.SetBackground(wxBrush(wxColour(248, 248, 250)));
    dc.Clear();
    dc.SelectObject(wxNullBitmap);
    return bmp;
}

wxBitmap LegendPaint(const std::function<void(wxGraphicsContext *, int, int)> &paint,
                     int w = kLegendSwatch, int h = kLegendSwatch) {
    wxBitmap bmp = LegendBlank(w, h);
    wxMemoryDC dc(bmp);
    wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
    if (gc) {
        paint(gc, w, h);
        delete gc;
    }
    dc.SelectObject(wxNullBitmap);
    return bmp;
}

wxBitmap LegendStateIcon(NodeStateIconKind kind) {
    return LegendPaint([kind](wxGraphicsContext *gc, int w, int h) {
        DrawNodeStateIcon(gc, wxRect(0, 0, w, h), kind);
    });
}

wxBitmap LegendKindBadge(bool has_input_variables) {
    return LegendPaint([has_input_variables](wxGraphicsContext *gc, int w, int h) {
        DrawNodeKindBadge(gc, wxRect(0, 0, w, h), has_input_variables);
    });
}

wxBitmap LegendColourDot(const wxColour &col, int r = 7) {
    return LegendPaint([&col, r](wxGraphicsContext *gc, int w, int h) {
        const double cx = w * 0.5;
        const double cy = h * 0.5;
        gc->SetBrush(wxBrush(col));
        gc->SetPen(wxPen(wxColour(std::max(0, col.Red() - 40), std::max(0, col.Green() - 40),
                                  std::max(0, col.Blue() - 40)),
                         1));
        gc->DrawEllipse(cx - r, cy - r, r * 2.0, r * 2.0);
    });
}

wxBitmap LegendColourChip(const wxColour &fill, const wxColour &border, int border_w = 2) {
    return LegendPaint([&fill, &border, border_w](wxGraphicsContext *gc, int w, int h) {
        const double pad = 6.0;
        gc->SetBrush(wxBrush(fill));
        gc->SetPen(wxPen(border, border_w));
        gc->DrawRoundedRectangle(pad, pad, w - pad * 2.0, h - pad * 2.0, 6.0);
    });
}

wxBitmap LegendRole(const char *tabler_name) {
    wxBitmap bmp = LegendBlank();
    wxBitmap icon = tabler_icon(tabler_name, wxSize(20, 20));
    if (icon.IsOk()) {
        wxMemoryDC dc(bmp);
        dc.DrawBitmap(icon, (kLegendSwatch - 20) / 2, (kLegendSwatch - 20) / 2, true);
        dc.SelectObject(wxNullBitmap);
    }
    return bmp;
}

struct LegendSection {
    wxPanel *panel = nullptr;
    wxFlexGridSizer *grid = nullptr;
};

LegendSection MakeLegendSection(wxWindow *parent, const wxString &title) {
    LegendSection out;
    out.panel = new wxPanel(parent);
    auto *sizer = new wxBoxSizer(wxVERTICAL);
    auto *heading = new wxStaticText(out.panel, wxID_ANY, title);
    wxFont f = heading->GetFont();
    f.MakeBold();
    heading->SetFont(f);
    sizer->Add(heading, 0, wxBOTTOM, 6);
    out.grid = new wxFlexGridSizer(0, 2, 6, 10);
    out.grid->AddGrowableCol(1, 1);
    sizer->Add(out.grid, 1, wxEXPAND);
    out.panel->SetSizer(sizer);
    return out;
}

void AddLegendRow(LegendSection &section, const wxBitmap &sample, const wxString &text) {
    section.grid->Add(new wxStaticBitmap(section.panel, wxID_ANY, sample), 0,
                      wxALIGN_CENTER_VERTICAL);
    auto *label = new wxStaticText(section.panel, wxID_ANY, text);
    label->Wrap(420);
    section.grid->Add(label, 0, wxALIGN_CENTER_VERTICAL | wxEXPAND);
}

/* Key chord badge (nm-connection-screen .ncs-badge). */
wxPanel *MakeKeyBadge(wxWindow *parent, const wxString &keys) {
    auto *badge = new wxPanel(parent, wxID_ANY);
    const wxColour accent = ios_accent();
    badge->SetBackgroundColour(wxColour(
        static_cast<unsigned char>(std::min(255, accent.Red() + (255 - accent.Red()) * 82 / 100)),
        static_cast<unsigned char>(std::min(255, accent.Green() + (255 - accent.Green()) * 82 / 100)),
        static_cast<unsigned char>(std::min(255, accent.Blue() + (255 - accent.Blue()) * 82 / 100))));
    auto *sizer = new wxBoxSizer(wxHORIZONTAL);
    auto *label = new wxStaticText(badge, wxID_ANY, keys);
    label->SetForegroundColour(accent);
    wxFont f = label->GetFont();
    f.MakeBold();
    label->SetFont(f);
    sizer->Add(label, 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, 4);
    badge->SetSizer(sizer);
    badge->SetMinSize(wxSize(96, -1));
    return badge;
}

/* One shortcut row: icon | key badge | description (nm-connection-screen layout). */
wxPanel *MakeShortcutEntry(wxWindow *parent, const char *tabler, const char *keys,
                           const char *desc) {
    auto *row = new wxPanel(parent);
    row->SetBackgroundColour(parent->GetBackgroundColour());
    auto *sizer = new wxBoxSizer(wxHORIZONTAL);
    const wxBitmap icon = tabler_icon(tabler, wxSize(18, 18));
    if (icon.IsOk()) {
        sizer->Add(new wxStaticBitmap(row, wxID_ANY, icon), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
    } else {
        sizer->AddSpacer(28);
    }
    sizer->Add(MakeKeyBadge(row, wxString::FromUTF8(keys)), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
    auto *v = new wxStaticText(row, wxID_ANY, wxString::FromUTF8(desc));
    sizer->Add(v, 1, wxALIGN_CENTER_VERTICAL | wxEXPAND);
    row->SetSizer(sizer);
    return row;
}

} /* namespace */

void show_shortcuts_dialog(wxWindow *parent) {
    /* Flat two-column list aligned with nm-connection-screen ui_shortcuts_open. */
    wxDialog dlg(parent, wxID_ANY, wxString::FromUTF8("Keyboard shortcuts"), wxDefaultPosition,
                 wxSize(720, 520));
    dlg.SetBackgroundColour(ios_bg());
    auto *root = new wxBoxSizer(wxVERTICAL);

    auto *hdr = new wxBoxSizer(wxHORIZONTAL);
    hdr->Add(new wxStaticBitmap(&dlg, wxID_ANY, tabler_icon("keyboard", wxSize(22, 22))), 0,
             wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
    auto *title = new wxStaticText(&dlg, wxID_ANY, wxString::FromUTF8("Shortcuts"));
    wxFont title_font = title->GetFont();
    title_font.SetPointSize(title_font.GetPointSize() + 2);
    title_font.MakeBold();
    title->SetFont(title_font);
    hdr->Add(title, 0, wxALIGN_CENTER_VERTICAL);
    root->Add(hdr, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 20);

    struct Row {
        const char *icon;
        const char *keys;
        const char *desc;
    };
    static const Row rows[] = {
        {"file-import", "Ctrl+U", "Use… (open SOP)"},
        {"folder-open", "Ctrl+O", "Open… (project directory)"},
        {"device-floppy", "Ctrl+S", "Save project status (sop/status)"},
        {"logout", "Ctrl+Q", "Exit"},
        {"player-skip-forward", "F8", "Make (run step, then next on success)"},
        {"bolt", "Ctrl+Enter", "Execute / Get / Code (stay on step)"},
        {"player-play", "F5", "Run auto-run from current step"},
        {"player-pause", "F9", "Pause after the current in-flight step"},
        {"player-skip-back", "F7", "Back"},
        {"player-skip-forward", "Win+Shift+F8", "Global Make (same as F8; quiet if Batch on)"},
        {"player-skip-back", "Win+Shift+F7", "Global Back (system-wide; notifies)"},
        {"home", "Win+Shift+Home", "Reset process to -o origin (or first step)"},
        {"click", "Enter", "Set location to selected / focused graph node"},
        {"click", "Double-click", "Set location to clicked graph node"},
        {"circle-dot", "Click state icon", "Switch selective path (a/z); body click only previews"},
        {"settings", "Ctrl+1…9", "Config: enum “Switch to next”, then bits"},
        {"refresh", "Ctrl+0", "Config → Reset to defaults"},
        {"player-play", "Ctrl+B", "Toggle Batch mode (quiet Make; notifies)"},
        {"typography", "Ctrl+T", "Toggle Copy title only (clipboard gets step title)"},
        {"binary-tree", "F2", "Toggle Graph"},
        {"file-text", "Ctrl+;", "Toggle Loggings (right pane)"},
        {"pencil", "Ctrl+D", "Toggle Design mode (exit keeps layout)"},
        {"eye", "Ctrl+H", "Reveal all hidden nodes"},
        {"git-branch", "Ctrl+E", "Show excluded nodes (unchosen Select options)"},
        {"eye-off", "Ctrl+I", "Show ignored nodes (Require-* unmet; default off)"},
        {"trash", "Del (Design)", "Hide step as placeholder join"},
        {"keyboard", "F1", "This shortcuts window"},
        {"list-details", "Help → Legends", "Graph overlays & colours"},
        {"zoom-in", "Ctrl+Wheel", "Zoom graph in / out"},
        {"arrows-vertical", "Wheel", "Pan graph up / down"},
    };
    constexpr int n = static_cast<int>(sizeof(rows) / sizeof(rows[0]));
    const int half = (n + 1) / 2;

    auto *scroll = new wxScrolledWindow(&dlg, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                        wxVSCROLL | wxBORDER_NONE);
    scroll->SetBackgroundColour(ios_bg());
    scroll->SetScrollRate(0, 12);
    scroll->ShowScrollbars(wxSHOW_SB_NEVER, wxSHOW_SB_DEFAULT);

    auto *grid = new wxFlexGridSizer(0, 2, 10, 24);
    grid->AddGrowableCol(0, 1);
    grid->AddGrowableCol(1, 1);
    for (int i = 0; i < half; i++) {
        grid->Add(MakeShortcutEntry(scroll, rows[i].icon, rows[i].keys, rows[i].desc), 1,
                  wxEXPAND);
        const int j = i + half;
        if (j < n) {
            grid->Add(MakeShortcutEntry(scroll, rows[j].icon, rows[j].keys, rows[j].desc), 1,
                      wxEXPAND);
        } else {
            grid->AddSpacer(1);
        }
    }
    auto *inner = new wxBoxSizer(wxVERTICAL);
    inner->Add(grid, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 20);
    scroll->SetSizer(inner);
    root->Add(scroll, 1, wxEXPAND);

    auto *close_btn = new wxButton(&dlg, wxID_OK, wxString::FromUTF8("Close"));
    root->Add(close_btn, 0, wxALIGN_RIGHT | wxALL, 16);
    dlg.SetSizer(root);
    dlg.Bind(wxEVT_CHAR_HOOK, [&dlg](wxKeyEvent &evt) {
        if (evt.GetKeyCode() == WXK_ESCAPE) {
            dlg.EndModal(wxID_CANCEL);
            return;
        }
        evt.Skip();
    });
    dlg.Layout();
    scroll->FitInside();
    scroll->Scroll(0, 0);
    centre_on_same_display(&dlg, parent);
    dlg.ShowModal();
}

void show_legends_dialog(wxWindow *parent) {
    wxDialog dlg(parent, wxID_ANY, wxString::FromUTF8("Graph Legends"), wxDefaultPosition,
                 wxSize(560, 560));
    auto *root = new wxBoxSizer(wxVERTICAL);

    auto *scroll = new wxScrolledWindow(&dlg, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                        wxVSCROLL | wxBORDER_NONE);
    scroll->SetScrollRate(0, 12);
    scroll->ShowScrollbars(wxSHOW_SB_NEVER, wxSHOW_SB_DEFAULT);
    auto *inner = new wxBoxSizer(wxVERTICAL);

    auto add_section = [&](LegendSection section) {
        if (inner->GetItemCount() > 0) {
            inner->Add(new wxStaticLine(scroll), 0, wxEXPAND | wxLEFT | wxRIGHT, 12);
        }
        inner->Add(section.panel, 0, wxEXPAND | wxALL, 12);
    };

    {
        auto sec = MakeLegendSection(scroll, wxString::FromUTF8("State icon (bottom-right)"));
        AddLegendRow(sec, LegendStateIcon(NodeStateIconKind::Enabled),
                     wxString::FromUTF8("Green dot — step is enabled / on the selective path"));
        AddLegendRow(sec, LegendStateIcon(NodeStateIconKind::Disabled),
                     wxString::FromUTF8("Gray dot — excluded or not on the selective path"));
        AddLegendRow(sec, LegendStateIcon(NodeStateIconKind::Succeeded),
                     wxString::FromUTF8("Green check — step completed successfully"));
        AddLegendRow(sec, LegendStateIcon(NodeStateIconKind::Failed),
                     wxString::FromUTF8("Red cross — step failed"));
        add_section(sec);
    }

    {
        auto sec = MakeLegendSection(scroll, wxString::FromUTF8("Kind badge (top-right)"));
        AddLegendRow(sec, LegendKindBadge(true),
                     wxString::FromUTF8("V — variant step (has pre-run <select>/<optional>/<input>)"));
        AddLegendRow(sec, LegendKindBadge(false),
                     wxString::FromUTF8("△ — plain fixed step (no input variables)"));
        add_section(sec);
    }

    {
        auto sec = MakeLegendSection(scroll, wxString::FromUTF8("Role icon (top-left)"));
        AddLegendRow(sec, LegendRole("terminal-2"), wxString::FromUTF8("Shell — run a shell command"));
        AddLegendRow(sec, LegendRole("message-circle"),
                     wxString::FromUTF8("Chat — prompt / paste for an LLM chat agent"));
        AddLegendRow(sec, LegendRole("code"), wxString::FromUTF8("Code — coding agent (code / codex)"));
        AddLegendRow(sec, LegendRole("palette"), wxString::FromUTF8("Figm — design / Figma-oriented step"));
        add_section(sec);
    }

    {
        auto sec = MakeLegendSection(scroll, wxString::FromUTF8("Node fill (status)"));
        AddLegendRow(sec, LegendColourChip(wxColour(255, 255, 255), wxColour(209, 209, 214)),
                     wxString::FromUTF8("White — pending / not started"));
        AddLegendRow(sec, LegendColourChip(wxColour(186, 230, 253), wxColour(56, 170, 230)),
                     wxString::FromUTF8("Sky blue — started, waiting / pending again"));
        AddLegendRow(sec, LegendColourChip(wxColour(255, 214, 165), wxColour(255, 149, 0)),
                     wxString::FromUTF8("Orange — running"));
        AddLegendRow(sec, LegendColourChip(wxColour(198, 239, 206), wxColour(52, 168, 83)),
                     wxString::FromUTF8("Green fill — complete"));
        AddLegendRow(sec, LegendColourChip(wxColour(255, 205, 200), wxColour(255, 59, 48)),
                     wxString::FromUTF8("Red fill — error"));
        AddLegendRow(sec, LegendColourChip(wxColour(200, 200, 205), wxColour(110, 110, 115)),
                     wxString::FromUTF8("Gray fill — excluded / ignored (not included)"));
        AddLegendRow(sec, LegendColourChip(SopGraphCurrentGreen(), wxColour(34, 120, 70), 4),
                     wxString::FromUTF8("Mint + thick border — current location"));
        add_section(sec);
    }

    {
        auto sec = MakeLegendSection(scroll, wxString::FromUTF8("Join discs"));
        AddLegendRow(sec, LegendColourDot(SopGraphAccentColour()),
                     wxString::FromUTF8("Blue disc — multi-parent / hub on the active path"));
        AddLegendRow(sec, LegendColourDot(SopGraphForkColour()),
                     wxString::FromUTF8("Gray disc — hub off the active path (fork)"));
        AddLegendRow(sec, LegendColourDot(wxColour(90, 90, 100)),
                     wxString::FromUTF8("Dark gray — placeholder (Design-mode hidden step)"));
        AddLegendRow(sec, LegendColourDot(wxColour(120, 80, 160)),
                     wxString::FromUTF8("Purple — share-reduced join (collapsed shared chain)"));
        AddLegendRow(sec, LegendColourDot(wxColour(40, 130, 140)),
                     wxString::FromUTF8("Teal — con-join (collapsed child chain)"));
        add_section(sec);
    }

    {
        auto sec = MakeLegendSection(scroll, wxString::FromUTF8("Edges"));
        AddLegendRow(sec, LegendColourDot(SopGraphAccentColour(), 5),
                     wxString::FromUTF8("Blue stroke — edge on the active path (or touching selection)"));
        AddLegendRow(sec, LegendColourDot(SopGraphForkColour(), 5),
                     wxString::FromUTF8("Gray stroke — inactive fork / alternate path"));
        add_section(sec);
    }

    scroll->SetSizer(inner);
    root->Add(scroll, 1, wxEXPAND);
    root->Add(new wxButton(&dlg, wxID_OK, wxString::FromUTF8("Close")), 0, wxALIGN_CENTER | wxALL, 12);
    dlg.SetSizer(root);
    dlg.Layout();
    scroll->FitInside();
    scroll->Scroll(0, 0);
    centre_on_same_display(&dlg, parent);
    dlg.ShowModal();
}

void show_license_dialog(wxWindow *parent) {
    std::ifstream in("LICENSE");
    if (!in) {
#ifdef SOURCE_ROOT
        in.open(std::string(SOURCE_ROOT) + "/LICENSE");
#endif
    }
    std::ostringstream body;
    body << in.rdbuf();
    const std::string soft = SoftWrapLicenseText(body.str());

    wxDialog dlg(parent, wxID_ANY, wxString::FromUTF8("License"), wxDefaultPosition, wxSize(680, 460));
    auto *root = new wxBoxSizer(wxVERTICAL);

    auto *scroll =
        new wxScrolledWindow(&dlg, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_SUNKEN);
    scroll->SetScrollRate(0, 16);
    scroll->ShowScrollbars(wxSHOW_SB_NEVER, wxSHOW_SB_DEFAULT);

    auto *inner = new wxBoxSizer(wxVERTICAL);
    constexpr int kPad = 12;
    struct Para {
        wxString text;
        wxStaticText *label = nullptr;
    };
    std::vector<Para> paras;
    {
        std::istringstream split(soft);
        std::string chunk;
        std::string line;
        while (std::getline(split, line)) {
            if (line.empty()) {
                if (!chunk.empty()) {
                    paras.push_back({wxString::FromUTF8(chunk), nullptr});
                    chunk.clear();
                }
                continue;
            }
            if (!chunk.empty()) {
                chunk += ' ';
            }
            chunk += line;
        }
        if (!chunk.empty()) {
            paras.push_back({wxString::FromUTF8(chunk), nullptr});
        }
    }
    for (auto &p : paras) {
        p.label = new wxStaticText(scroll, wxID_ANY, p.text);
        inner->Add(p.label, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, kPad);
    }
    inner->AddSpacer(kPad);
    scroll->SetSizer(inner);
    root->Add(scroll, 1, wxEXPAND | wxALL, 12);
    root->Add(new wxButton(&dlg, wxID_OK, wxString::FromUTF8("Close")), 0, wxALIGN_CENTER | wxBOTTOM, 12);
    dlg.SetSizer(root);

    auto reflow = [scroll, &paras]() {
        const int wrap_w = std::max(120, scroll->GetClientSize().GetWidth() - kPad * 2);
        for (auto &p : paras) {
            if (!p.label) {
                continue;
            }
            p.label->SetLabel(p.text);
            p.label->Wrap(wrap_w);
        }
        scroll->FitInside();
    };
    scroll->Bind(wxEVT_SIZE, [reflow](wxSizeEvent &evt) {
        evt.Skip();
        reflow();
    });
    dlg.Layout();
    reflow();
    scroll->Scroll(0, 0);
    centre_on_same_display(&dlg, parent);
    dlg.ShowModal();
}

void show_about_dialog(wxWindow *parent) {
    wxDialog dlg(parent, wxID_ANY, wxString::FromUTF8("About sopwin"), wxDefaultPosition, wxSize(460, 220));
    auto *root = new wxBoxSizer(wxVERTICAL);
    auto *header = new wxBoxSizer(wxHORIZONTAL);
    header->Add(new wxStaticBitmap(&dlg, wxID_ANY,
                                   tabler_icon("terminal-2", wxSize(64, 64))),
                0, wxALL, 12);
    auto *text_col = new wxBoxSizer(wxVERTICAL);
    auto *app_name = new wxStaticText(&dlg, wxID_ANY, wxString::FromUTF8("sopwin"));
    wxFont title_font = app_name->GetFont();
    title_font.SetPointSize(title_font.GetPointSize() + 6);
    title_font.MakeBold();
    app_name->SetFont(title_font);
    text_col->Add(app_name, 0, wxBOTTOM, 4);
    text_col->Add(new wxStaticText(&dlg, wxID_ANY,
                                   wxString::Format(wxString::FromUTF8("Version %s"),
                                                    wxString::FromUTF8(PROJECT_VERSION))),
                  0, wxBOTTOM, 4);
    text_col->Add(new wxStaticText(&dlg, wxID_ANY,
                                   wxString::Format(wxString::FromUTF8("Copyright (C) %d %s"), PROJECT_YEAR,
                                                    wxString::FromUTF8(PROJECT_AUTHOR))),
                  0, wxBOTTOM, 8);
    text_col->Add(new wxStaticText(
                      &dlg, wxID_ANY,
                      wxString::FromUTF8("Guide project construction through SOP workflow steps.")),
                  0);
    /* wxEXPAND + vertical align is illegal in a horizontal box sizer. */
    header->Add(text_col, 1, wxEXPAND | wxRIGHT, 12);
    root->Add(header, 1, wxEXPAND);
    root->Add(new wxButton(&dlg, wxID_OK, wxString::FromUTF8("Close")), 0, wxALIGN_CENTER | wxBOTTOM, 12);
    dlg.SetSizer(root);
    centre_on_same_display(&dlg, parent);
    dlg.ShowModal();
}
