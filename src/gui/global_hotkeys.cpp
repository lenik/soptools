/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "gui/global_hotkeys.hpp"

#include <atomic>
#include <thread>
#include <unistd.h>

#include <wx/app.h>

#if defined(__WXGTK__) || defined(__WXGTK3__)
#include <X11/Xlib.h>
#include <X11/keysym.h>
#define SOP_HAVE_X11 1
#else
#define SOP_HAVE_X11 0
#endif

struct SopGlobalHotkeys::Impl {
#if SOP_HAVE_X11
    Display *dpy = nullptr;
    Window root = 0;
    std::atomic<bool> running{false};
    std::thread worker;
    Handler on_back;
    Handler on_make;
    int key_f11 = 0;
    int key_f12 = 0;

    static constexpr unsigned grab_mods[] = {
        Mod4Mask | ShiftMask,
        Mod4Mask | ShiftMask | LockMask,
        Mod4Mask | ShiftMask | Mod2Mask,
        Mod4Mask | ShiftMask | LockMask | Mod2Mask,
    };

    void grab_all() {
        if (!dpy || !key_f11 || !key_f12) {
            return;
        }
        for (unsigned mods : grab_mods) {
            XGrabKey(dpy, key_f11, mods, root, True, GrabModeAsync, GrabModeAsync);
            XGrabKey(dpy, key_f12, mods, root, True, GrabModeAsync, GrabModeAsync);
        }
        XSync(dpy, False);
    }

    void ungrab_all() {
        if (!dpy || !key_f11 || !key_f12) {
            return;
        }
        for (unsigned mods : grab_mods) {
            XUngrabKey(dpy, key_f11, mods, root);
            XUngrabKey(dpy, key_f12, mods, root);
        }
        XSync(dpy, False);
    }

    void loop() {
        while (running.load()) {
            if (!dpy) {
                break;
            }
            while (XPending(dpy) > 0) {
                XEvent ev;
                XNextEvent(dpy, &ev);
                if (ev.type != KeyPress) {
                    continue;
                }
                const KeyCode kc = static_cast<KeyCode>(ev.xkey.keycode);
                Handler fn;
                if (kc == key_f11) {
                    fn = on_back;
                } else if (kc == key_f12) {
                    fn = on_make;
                }
                if (fn && wxTheApp) {
                    wxTheApp->CallAfter(fn);
                }
            }
            /* Brief sleep so we do not spin when idle. */
            usleep(50000);
        }
    }
#endif
};

SopGlobalHotkeys::SopGlobalHotkeys() : impl_(std::make_unique<Impl>()) {}

SopGlobalHotkeys::~SopGlobalHotkeys() { stop(); }

bool SopGlobalHotkeys::start(Handler on_back, Handler on_make) {
    stop();
#if SOP_HAVE_X11
    /* Xlib is not thread-safe by default; enable before OpenDisplay. */
    XInitThreads();
    impl_->dpy = XOpenDisplay(nullptr);
    if (!impl_->dpy) {
        return false;
    }
    impl_->root = DefaultRootWindow(impl_->dpy);
    impl_->key_f11 = XKeysymToKeycode(impl_->dpy, XK_F11);
    impl_->key_f12 = XKeysymToKeycode(impl_->dpy, XK_F12);
    if (!impl_->key_f11 || !impl_->key_f12) {
        XCloseDisplay(impl_->dpy);
        impl_->dpy = nullptr;
        return false;
    }
    impl_->on_back = std::move(on_back);
    impl_->on_make = std::move(on_make);
    impl_->grab_all();
    impl_->running = true;
    impl_->worker = std::thread([this]() { impl_->loop(); });
    return true;
#else
    (void)on_back;
    (void)on_make;
    return false;
#endif
}

void SopGlobalHotkeys::stop() {
#if SOP_HAVE_X11
    if (!impl_) {
        return;
    }
    impl_->running = false;
    if (impl_->worker.joinable()) {
        impl_->worker.join();
    }
    if (impl_->dpy) {
        impl_->ungrab_all();
        XCloseDisplay(impl_->dpy);
        impl_->dpy = nullptr;
    }
    impl_->on_back = nullptr;
    impl_->on_make = nullptr;
#endif
}
