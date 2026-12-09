#ifndef GUI_GLOBAL_HOTKEYS_HPP
#define GUI_GLOBAL_HOTKEYS_HPP

#include <functional>
#include <memory>

/*
 * System-wide Super+Shift+F7 Back / F8 Make / Home reset (X11).
 * Callbacks on wx main thread. No-op when X11 is unavailable.
 */
class SopGlobalHotkeys {
public:
    using Handler = std::function<void()>;

    SopGlobalHotkeys();
    ~SopGlobalHotkeys();

    SopGlobalHotkeys(const SopGlobalHotkeys &) = delete;
    SopGlobalHotkeys &operator=(const SopGlobalHotkeys &) = delete;

    /* Super+Shift+F7 → on_back, F8 → on_make, Home → on_home. */
    bool start(Handler on_back, Handler on_make, Handler on_home = {});
    void stop();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

#endif /* GUI_GLOBAL_HOTKEYS_HPP */
