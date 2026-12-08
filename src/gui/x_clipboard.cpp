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
    std::mutex mu; /* data_ + lifecycle only; never hold across XLockDisplay */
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

    bool ensure() {
        if (dpy && win) {
            return true;
        }
        XInitThreads();
        dpy = XOpenDisplay(nullptr);
        if (!dpy) {
            return false;
        }
        /* Mapped InputOutput 1×1 off-screen — same class xclip uses; GTK is
         * happier than with an InputOnly owner. */
        win = XCreateSimpleWindow(dpy, DefaultRootWindow(dpy), -100, -100, 1, 1, 0, 0, 0);
        if (!win) {
            XCloseDisplay(dpy);
            dpy = nullptr;
            return false;
        }
        XSelectInput(dpy, win, StructureNotifyMask | PropertyChangeMask);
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

    bool is_text(Atom t, Atom u, Atom tx, Atom p, Atom pu) const {
        return t == u || t == XA_STRING || t == tx || t == p || t == pu;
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
        Atom clip_a = None, targets_a = None, utf8_a = None, text_a = None, plain_a = None,
             plain_u = None;
        {
            std::lock_guard<std::mutex> lock(mu);
            local = dpy;
            if (!local) {
                return;
            }
            clip_a = clipboard;
            targets_a = targets;
            utf8_a = utf8;
            text_a = text;
            plain_a = text_plain;
            plain_u = text_plain_utf8;
            if (req.selection != clip_a && req.selection != XA_PRIMARY) {
                XLockDisplay(local);
                XSendEvent(local, req.requestor, False, 0, &notify);
                XFlush(local);
                XUnlockDisplay(local);
                return;
            }
            payload = data_;
        }

        const Atom prop = (req.property != None) ? req.property : req.target;
        XLockDisplay(local);
        if (req.target == targets_a) {
            /* Xlib format=32 expects an array of longs on LP64. */
            const long list[] = {static_cast<long>(targets_a), static_cast<long>(utf8_a),
                                 static_cast<long>(plain_u),   static_cast<long>(plain_a),
                                 static_cast<long>(XA_STRING), static_cast<long>(text_a)};
            XChangeProperty(local, req.requestor, prop, XA_ATOM, 32, PropModeReplace,
                            reinterpret_cast<const unsigned char *>(list),
                            static_cast<int>(sizeof(list) / sizeof(list[0])));
            notify.xselection.property = prop;
        } else if (is_text(req.target, utf8_a, text_a, plain_a, plain_u)) {
            const Atom type = (req.target == XA_STRING) ? XA_STRING : req.target;
            XChangeProperty(local, req.requestor, prop, type, 8, PropModeReplace,
                            reinterpret_cast<const unsigned char *>(payload.data()),
                            static_cast<int>(payload.size()));
            notify.xselection.property = prop;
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
            usleep(2000);
        }
    }

    bool set_utf8(const std::string &utf8_text) {
        Display *local = nullptr;
        Window w = 0;
        Atom clip_a = None;
        {
            std::lock_guard<std::mutex> lock(mu);
            if (!ensure()) {
                return false;
            }
            data_ = utf8_text;
            local = dpy;
            w = win;
            clip_a = clipboard;
        }
        XLockDisplay(local);
        XSetSelectionOwner(local, clip_a, w, CurrentTime);
        XSetSelectionOwner(local, XA_PRIMARY, w, CurrentTime);
        XFlush(local);
        const bool owned = XGetSelectionOwner(local, clip_a) == w;
        XUnlockDisplay(local);
        return owned;
    }
};

XClipboardHolder &holder() {
    static XClipboardHolder h;
    return h;
}

} /* namespace */

bool x_clipboard_set_utf8(const std::string &utf8) { return holder().set_utf8(utf8); }
