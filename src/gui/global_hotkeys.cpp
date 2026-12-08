/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "gui/global_hotkeys.hpp"

#include <atomic>
#include <cstdio>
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

#if SOP_HAVE_X11
namespace {
std::atomic<int> g_grab_bad_access{0};

int GrabErrorHandler(Display *, XErrorEvent *ev) {
    if (ev && ev->error_code == BadAccess) {
        g_grab_bad_access.fetch_add(1);
    }
    return 0;
}

constexpr unsigned kGrabMods[] = {
    Mod4Mask | ShiftMask,
    Mod4Mask | ShiftMask | LockMask,
    Mod4Mask | ShiftMask | Mod2Mask,
    Mod4Mask | ShiftMask | LockMask | Mod2Mask,
};
} /* namespace */
#endif

struct SopGlobalHotkeys::Impl {
#if SOP_HAVE_X11
    Display *dpy = nullptr;
    Window root = 0;
    std::atomic<bool> running{false};
    std::thread worker;
    Handler on_back;
    Handler on_make;
    KeyCode key_f7 = 0;
    KeyCode key_f8 = 0;

    void ungrab_all() {
        if (!dpy || !key_f7 || !key_f8) {
            return;
        }
        for (unsigned mods : kGrabMods) {
            XUngrabKey(dpy, key_f7, mods, root);
            XUngrabKey(dpy, key_f8, mods, root);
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
                if (kc == key_f7) {
                    fn = on_back;
                } else if (kc == key_f8) {
                    fn = on_make;
                }
                if (fn && wxTheApp) {
                    wxTheApp->CallAfter(fn);
                }
            }
            usleep(20000);
        }
    }
#endif
};

SopGlobalHotkeys::SopGlobalHotkeys() : impl_(std::make_unique<Impl>()) {}

SopGlobalHotkeys::~SopGlobalHotkeys() { stop(); }

bool SopGlobalHotkeys::start(Handler on_back, Handler on_make) {
    stop();
#if SOP_HAVE_X11
    XInitThreads();
    impl_->dpy = XOpenDisplay(nullptr);
    if (!impl_->dpy) {
        return false;
    }
    impl_->root = DefaultRootWindow(impl_->dpy);
    impl_->key_f7 = XKeysymToKeycode(impl_->dpy, XK_F7);
    impl_->key_f8 = XKeysymToKeycode(impl_->dpy, XK_F8);
    if (!impl_->key_f7 || !impl_->key_f8) {
        XCloseDisplay(impl_->dpy);
        impl_->dpy = nullptr;
        return false;
    }
    impl_->on_back = std::move(on_back);
    impl_->on_make = std::move(on_make);

    g_grab_bad_access.store(0);
    int (*prev)(Display *, XErrorEvent *) = XSetErrorHandler(GrabErrorHandler);
    for (unsigned mods : kGrabMods) {
        XGrabKey(impl_->dpy, impl_->key_f7, mods, impl_->root, True, GrabModeAsync, GrabModeAsync);
        XGrabKey(impl_->dpy, impl_->key_f8, mods, impl_->root, True, GrabModeAsync, GrabModeAsync);
    }
    XSync(impl_->dpy, False);
    XSetErrorHandler(prev);
    const int bad = g_grab_bad_access.load();
    if (bad > 0) {
        std::fprintf(stderr,
                     "sopwin: Win+Shift+F7/F8: %d XGrabKey conflict(s) (BadAccess) — "
                     "another client may own these chords\n",
                     bad);
    }

    impl_->running = true;
    impl_->worker = std::thread([this]() { impl_->loop(); });
    /* Succeed if at least some grabs stuck (not every variant BadAccess). */
    const int total = static_cast<int>(sizeof(kGrabMods) / sizeof(kGrabMods[0]) * 2);
    return bad < total;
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
