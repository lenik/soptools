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
        /* Unmapped InputOutput window (same pattern as xclip) — no focus steal. */
        win = XCreateSimpleWindow(dpy, RootWindow(dpy, screen), -100, -100, 1, 1, 0, 0, 0);
        if (!win) {
            XCloseDisplay(dpy);
            dpy = nullptr;
            return false;
        }
        clipboard = XInternAtom(dpy, "CLIPBOARD", False);
        targets = XInternAtom(dpy, "TARGETS", False);
        utf8 = XInternAtom(dpy, "UTF8_STRING", False);
        text = XInternAtom(dpy, "TEXT", False);
        if (!running.exchange(true)) {
            worker = std::thread([this]() { loop(); });
        }
        return true;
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
        Atom clip_atom;
        Atom targets_atom;
        Atom utf8_atom;
        Atom text_atom;
        {
            std::lock_guard<std::mutex> lock(mu);
            if (!dpy || req.selection != clipboard) {
                if (dpy) {
                    XLockDisplay(dpy);
                    XSendEvent(dpy, req.requestor, False, 0, &notify);
                    XFlush(dpy);
                    XUnlockDisplay(dpy);
                }
                return;
            }
            payload = data_;
            clip_atom = clipboard;
            targets_atom = targets;
            utf8_atom = utf8;
            text_atom = text;
            (void)clip_atom;
        }

        /* ICCCM: property None means use the target atom as the property name. */
        const Atom prop = (req.property != None) ? req.property : req.target;

        XLockDisplay(dpy);
        if (req.target == targets_atom) {
            const Atom list[] = {targets_atom, utf8_atom, XA_STRING, text_atom};
            XChangeProperty(dpy, req.requestor, prop, XA_ATOM, 32, PropModeReplace,
                            reinterpret_cast<const unsigned char *>(list), 4);
            notify.xselection.property = prop;
        } else if (req.target == utf8_atom || req.target == XA_STRING || req.target == text_atom) {
            const Atom type = (req.target == XA_STRING) ? XA_STRING : utf8_atom;
            XChangeProperty(dpy, req.requestor, prop, type, 8, PropModeReplace,
                            reinterpret_cast<const unsigned char *>(payload.data()),
                            static_cast<int>(payload.size()));
            notify.xselection.property = prop;
        } else {
            notify.xselection.property = None;
        }
        XSendEvent(dpy, req.requestor, False, 0, &notify);
        XFlush(dpy);
        XUnlockDisplay(dpy);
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
            usleep(10000);
        }
    }

    bool set_utf8(const std::string &utf8_text) {
        std::lock_guard<std::mutex> lock(mu);
        if (!ensure_unlocked()) {
            return false;
        }
        data_ = utf8_text;
        XLockDisplay(dpy);
        XSetSelectionOwner(dpy, clipboard, win, CurrentTime);
        XFlush(dpy);
        const bool owned = XGetSelectionOwner(dpy, clipboard) == win;
        XUnlockDisplay(dpy);
        return owned;
    }
};

XClipboardHolder &holder() {
    static XClipboardHolder h;
    return h;
}

} /* namespace */

bool x_clipboard_set_utf8(const std::string &utf8) { return holder().set_utf8(utf8); }
