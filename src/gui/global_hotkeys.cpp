/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "gui/global_hotkeys.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <dirent.h>
#include <fstream>
#include <string>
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

/* Base Super+Shift, plus NumLock / CapsLock variants so the chord still fires. */
constexpr unsigned kGrabMods[] = {
    Mod4Mask | ShiftMask,
    Mod4Mask | ShiftMask | LockMask,
    Mod4Mask | ShiftMask | Mod2Mask,
    Mod4Mask | ShiftMask | LockMask | Mod2Mask,
};

std::string other_sopwin_pids() {
    std::string out;
    const pid_t self = getpid();
    DIR *dir = opendir("/proc");
    if (!dir) {
        return out;
    }
    while (dirent *ent = readdir(dir)) {
        if (!ent->d_name[0] || ent->d_name[0] < '1' || ent->d_name[0] > '9') {
            continue;
        }
        const pid_t pid = static_cast<pid_t>(std::atoi(ent->d_name));
        if (pid <= 1 || pid == self) {
            continue;
        }
        std::ifstream in(std::string("/proc/") + ent->d_name + "/cmdline");
        std::string cmd;
        std::getline(in, cmd, '\0');
        if (cmd.find("sopwin") == std::string::npos) {
            continue;
        }
        if (!out.empty()) {
            out += ' ';
        }
        out += ent->d_name;
    }
    closedir(dir);
    return out;
}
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
    Handler on_home;
    KeyCode key_f7 = 0;
    KeyCode key_f8 = 0;
    KeyCode key_home = 0;

    void ungrab_all() {
        if (!dpy) {
            return;
        }
        for (unsigned mods : kGrabMods) {
            if (key_f7) {
                XUngrabKey(dpy, key_f7, mods, root);
            }
            if (key_f8) {
                XUngrabKey(dpy, key_f8, mods, root);
            }
            if (key_home) {
                XUngrabKey(dpy, key_home, mods, root);
            }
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
                } else if (key_home && kc == key_home) {
                    fn = on_home;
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

bool SopGlobalHotkeys::start(Handler on_back, Handler on_make, Handler on_home) {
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
    impl_->key_home = XKeysymToKeycode(impl_->dpy, XK_Home);
    if (!impl_->key_f7 || !impl_->key_f8) {
        XCloseDisplay(impl_->dpy);
        impl_->dpy = nullptr;
        return false;
    }
    impl_->on_back = std::move(on_back);
    impl_->on_make = std::move(on_make);
    impl_->on_home = std::move(on_home);

    /* Drop any leftover grabs on this display connection, then claim. */
    impl_->ungrab_all();

    g_grab_bad_access.store(0);
    int (*prev)(Display *, XErrorEvent *) = XSetErrorHandler(GrabErrorHandler);
    int f7_ok = 0;
    int f8_ok = 0;
    int home_ok = 0;
    for (unsigned mods : kGrabMods) {
        const int before = g_grab_bad_access.load();
        XGrabKey(impl_->dpy, impl_->key_f7, mods, impl_->root, True, GrabModeAsync, GrabModeAsync);
        XSync(impl_->dpy, False);
        if (g_grab_bad_access.load() == before) {
            f7_ok++;
        }
        const int before8 = g_grab_bad_access.load();
        XGrabKey(impl_->dpy, impl_->key_f8, mods, impl_->root, True, GrabModeAsync, GrabModeAsync);
        XSync(impl_->dpy, False);
        if (g_grab_bad_access.load() == before8) {
            f8_ok++;
        }
        if (impl_->key_home && impl_->on_home) {
            const int before_h = g_grab_bad_access.load();
            XGrabKey(impl_->dpy, impl_->key_home, mods, impl_->root, True, GrabModeAsync,
                     GrabModeAsync);
            XSync(impl_->dpy, False);
            if (g_grab_bad_access.load() == before_h) {
                home_ok++;
            }
        }
    }
    XSetErrorHandler(prev);
    const int bad = g_grab_bad_access.load();
    if (bad > 0) {
        const std::string others = other_sopwin_pids();
        std::fprintf(stderr,
                     "sopwin: Win+Shift+F7/F8/Home: %d XGrabKey conflict(s) (BadAccess)", bad);
        if (!others.empty()) {
            std::fprintf(stderr, " — other sopwin PID(s): %s (kill them and retry)",
                         others.c_str());
        } else {
            std::fprintf(stderr, " — another client owns these chords");
        }
        std::fprintf(stderr, "\n");
    }

    /* Need at least one successful grab for F7 and F8 (any lock-state variant). */
    if (f7_ok == 0 || f8_ok == 0) {
        impl_->ungrab_all();
        XCloseDisplay(impl_->dpy);
        impl_->dpy = nullptr;
        return false;
    }
    if (impl_->on_home && impl_->key_home && home_ok == 0) {
        std::fprintf(stderr, "sopwin: Win+Shift+Home grab failed (reset-process unavailable)\n");
    }

    impl_->running = true;
    impl_->worker = std::thread([this]() { impl_->loop(); });
    return true;
#else
    (void)on_back;
    (void)on_make;
    (void)on_home;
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
    impl_->on_home = nullptr;
#endif
}
