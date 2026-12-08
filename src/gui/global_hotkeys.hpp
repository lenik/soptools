#ifndef GUI_GLOBAL_HOTKEYS_HPP
#define GUI_GLOBAL_HOTKEYS_HPP

#include <functional>
#include <memory>

/*
 * System-wide Super+Shift+F11 Back / F12 Make (X11). Callbacks on wx main thread.
 * No-op when X11 is unavailable.
 */
class SopGlobalHotkeys {
public:
    using Handler = std::function<void()>;

    SopGlobalHotkeys();
    ~SopGlobalHotkeys();

    SopGlobalHotkeys(const SopGlobalHotkeys &) = delete;
    SopGlobalHotkeys &operator=(const SopGlobalHotkeys &) = delete;

    /* Register Super+Shift+F11 → on_back, Super+Shift+F12 → on_make. */
    bool start(Handler on_back, Handler on_make);
    void stop();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

#endif /* GUI_GLOBAL_HOTKEYS_HPP */
