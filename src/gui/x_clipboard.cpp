/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "gui/x_clipboard.hpp"

#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <unistd.h>

#include <X11/Xatom.h>
#include <X11/Xlib.h>

namespace {

struct XClipboardHolder {
    std::mutex mu; /* protects data_ + start/stop; X calls use XLockDisplay */
    Display *dpy = nullptr;
    Window win = 0;
    Atom clipboard = None;
    Atom targets = None;
    Atom utf8 = None;
    Atom text = None;
    Atom text_plain = None;
    Atom text_plain_utf8 = None;
    std::string data_;
    std::atomic<bool> running{false};
    std::thread worker;

    ~XClipboardHolder() { stop(); }

    void stop() {
        running = false;
        if (worker.joinable()) {
            worker.join();
        }
        std::lock_guard<std::mutex> lock(mu);
        if (dpy) {
            XLockDisplay(dpy);
            if (win) {
                XDestroyWindow(dpy, win);
                win = 0;
            }
            XUnlockDisplay(dpy);
            XCloseDisplay(dpy);
            dpy = nullptr;
        }
    }

    bool ensure_unlocked() {
        if (dpy && win) {
            return true;
        }
        XInitThreads();
        dpy = XOpenDisplay(nullptr);
        if (!dpy) {
            return false;
        }
        const int screen = DefaultScreen(dpy);
        /* Unmapped InputOnly owner — no mapped chrome, no focus steal (xclip-style). */
        XSetWindowAttributes attrs;
        std::memset(&attrs, 0, sizeof(attrs));
        attrs.override_redirect = True;
        win = XCreateWindow(dpy, RootWindow(dpy, screen), -100, -100, 1, 1, 0, 0, InputOnly,
                            CopyFromParent, CWOverrideRedirect, &attrs);
        if (!win) {
            XCloseDisplay(dpy);
            dpy = nullptr;
            return false;
        }
        clipboard = XInternAtom(dpy, "CLIPBOARD", False);
        targets = XInternAtom(dpy, "TARGETS", False);
        utf8 = XInternAtom(dpy, "UTF8_STRING", False);
        text = XInternAtom(dpy, "TEXT", False);
        text_plain = XInternAtom(dpy, "text/plain", False);
        text_plain_utf8 = XInternAtom(dpy, "text/plain;charset=utf-8", False);
        if (!running.exchange(true)) {
            worker = std::thread([this]() { loop(); });
        }
        return true;
    }

    bool is_text_target(Atom target, Atom utf8_atom, Atom text_atom, Atom plain, Atom plain_utf8) const {
        return target == utf8_atom || target == XA_STRING || target == text_atom || target == plain ||
               target == plain_utf8;
    }

    void handle_request(const XSelectionRequestEvent &req) {
        XEvent notify;
        std::memset(&notify, 0, sizeof(notify));
        notify.xselection.type = SelectionNotify;
        notify.xselection.display = req.display;
        notify.xselection.requestor = req.requestor;
        notify.xselection.selection = req.selection;
        notify.xselection.target = req.target;
        notify.xselection.property = None;
        notify.xselection.time = req.time;

        std::string payload;
        Display *local = nullptr;
        Atom targets_atom = None;
        Atom utf8_atom = None;
        Atom text_atom = None;
        Atom plain_atom = None;
        Atom plain_utf8_atom = None;
        Atom clip_atom = None;
        {
            std::lock_guard<std::mutex> lock(mu);
            local = dpy;
            if (!local) {
                return;
            }
            clip_atom = clipboard;
            targets_atom = targets;
            utf8_atom = utf8;
            text_atom = text;
            plain_atom = text_plain;
            plain_utf8_atom = text_plain_utf8;
            if (req.selection != clip_atom && req.selection != XA_PRIMARY) {
                XLockDisplay(local);
                XSendEvent(local, req.requestor, False, 0, &notify);
                XFlush(local);
                XUnlockDisplay(local);
                return;
            }
            payload = data_;
        }

        /* ICCCM: property None means use the target atom as the property name. */
        const Atom prop = (req.property != None) ? req.property : req.target;

        XLockDisplay(local);
        if (req.target == targets_atom) {
            /* format=32 data must be longs (Xlib LP64). Include MIME + UTF8_STRING
             * so GTK can pick text/plain;charset=utf-8 then fall back to UTF8_STRING. */
            const long list[] = {static_cast<long>(targets_atom), static_cast<long>(utf8_atom),
                                 static_cast<long>(plain_utf8_atom), static_cast<long>(plain_atom),
                                 static_cast<long>(XA_STRING), static_cast<long>(text_atom)};
            XChangeProperty(local, req.requestor, prop, XA_ATOM, 32, PropModeReplace,
                            reinterpret_cast<const unsigned char *>(list),
                            static_cast<int>(sizeof(list) / sizeof(list[0])));
            notify.xselection.property = prop;
        } else if (is_text_target(req.target, utf8_atom, text_atom, plain_atom, plain_utf8_atom)) {
            /* Property type must match the requested target for MIME atoms. */
            const Atom type = (req.target == XA_STRING) ? XA_STRING : req.target;
            XChangeProperty(local, req.requestor, prop, type, 8, PropModeReplace,
                            reinterpret_cast<const unsigned char *>(payload.data()),
                            static_cast<int>(payload.size()));
            notify.xselection.property = prop;
        } else {
            notify.xselection.property = None;
        }
        XSendEvent(local, req.requestor, False, 0, &notify);
        XFlush(local);
        XUnlockDisplay(local);
    }

    void loop() {
        while (running.load()) {
            Display *local = nullptr;
            {
                std::lock_guard<std::mutex> lock(mu);
                local = dpy;
            }
            if (!local) {
                break;
            }
            XLockDisplay(local);
            while (XPending(local) > 0) {
                XEvent ev;
                XNextEvent(local, &ev);
                XUnlockDisplay(local);
                if (ev.type == SelectionRequest) {
                    handle_request(ev.xselectionrequest);
                }
                XLockDisplay(local);
            }
            XUnlockDisplay(local);
            usleep(5000);
        }
    }

    bool set_utf8(const std::string &utf8_text) {
        /* Do not hold mu across XLockDisplay — the serve thread takes X then mu
         * in handle_request; that order deadlocked global Make clipboard copies. */
        Display *local = nullptr;
        Window local_win = 0;
        Atom clip_atom = None;
        {
            std::lock_guard<std::mutex> lock(mu);
            if (!ensure_unlocked()) {
                return false;
            }
            data_ = utf8_text;
            local = dpy;
            local_win = win;
            clip_atom = clipboard;
        }
        XLockDisplay(local);
        XSetSelectionOwner(local, clip_atom, local_win, CurrentTime);
        XSetSelectionOwner(local, XA_PRIMARY, local_win, CurrentTime);
        XFlush(local);
        const bool owned = XGetSelectionOwner(local, clip_atom) == local_win;
        XUnlockDisplay(local);
        /* Give the serve thread a beat before the first paste request. */
        usleep(2000);
        return owned;
    }
};

XClipboardHolder &holder() {
    static XClipboardHolder h;
    return h;
}

} /* namespace */

bool x_clipboard_set_utf8(const std::string &utf8) { return holder().set_utf8(utf8); }
