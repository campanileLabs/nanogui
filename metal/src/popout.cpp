/*
    src/popout.cpp -- dialogs and popups hosted in their own native window, so
    that they can be dragged outside of the main window

    All rights reserved. Use of this source code is governed by a
    BSD-style license that can be found in the LICENSE.txt file.
*/

#include "popout.h"
#include <nanogui/popup.h>
#include <nanogui/theme.h>
#include <nanogui/opengl.h>
#include <algorithm>

NAMESPACE_BEGIN(nanogui)

extern std::vector<std::pair<GLFWwindow *, Screen *>> __nanogui_screens;

#if defined(__APPLE__)
extern bool left_button_down_osx(); // darwin.mm
extern void attach_child_window_osx(GLFWwindow *owner, GLFWwindow *child);

/* A popout being dragged. It is moved here rather than by AppKit, which lags
   with child windows and cannot take over a drag begun in another window */
static GLFWwindow *follow_window = nullptr;
static Vector2i follow_offset(0); // cursor relative to its top left

static Vector2i cursor_in_window(GLFWwindow *window) {
    double x, y;
    glfwGetCursorPos(window, &x, &y);
    return Vector2i((int) x, (int) y);
}

static void follow_mouse() {
    if (!follow_window)
        return;
    bool open = false;
    for (auto kv : __nanogui_screens)
        open |= kv.first == follow_window;
    if (!open || !left_button_down_osx()) {
        follow_window = nullptr;
        return;
    }
    Vector2i pos;
    glfwGetWindowPos(follow_window, &pos[0], &pos[1]);
    pos += cursor_in_window(follow_window) - follow_offset;
    glfwSetWindowPos(follow_window, pos.x(), pos.y());
}
#endif

/// Gap between a popup button's window and the popup opened next to it
static constexpr int POPOUT_GAP = 12;

class PopoutScreen : public Screen {
public:
    PopoutScreen(Screen *owner, const Vector2i &size, std::string_view caption)
        : Screen(size, caption, false, false, false, owner->has_depth_buffer(),
                 owner->has_stencil_buffer(), owner->has_float_buffer()),
          owner(owner) { }

    using Screen::perform_layout;

    /// Follow size changes of the content, e.g. after a tab was added
    virtual void perform_layout(NVGcontext *ctx) override {
        if (!window || child_index(window.get()) < 0)
            return;
        Vector2i size = content_size(window.get(), ctx);
        if (size != m_size)
            set_size(size);
        window->set_size(size);
        window->perform_layout(ctx);
    }

    static Vector2i content_size(const Window *window, NVGcontext *ctx) {
        Vector2i size = window->preferred_size(ctx),
                 fixed = window->fixed_size();
        return Vector2i(fixed.x() ? fixed.x() : size.x(),
                        fixed.y() ? fixed.y() : size.y());
    }

    Screen *owner;
    ref<Window> window;
    /// Set for popups: the button that opens and closes this window
    ref<PopupButton> button;
    bool modal = false;
    /// Set for popups that were moved with their pop-out button
    bool by_user = false;

    /* What is needed to move the window back */
    std::string title;
    Vector2i home_position, home_size;
};

/// Guard against use of a screen that has been destroyed in the meantime
static bool screen_alive(const Screen *screen) {
    for (auto kv : __nanogui_screens)
        if (kv.second == screen)
            return true;
    return false;
}

#if defined(__APPLE__)
bool popout_drag_window(Screen *screen) {
    follow_window = screen->glfw_window();
    follow_offset = cursor_in_window(follow_window);
    screen->cancel_drag();
    return true;
}
#else
/// Window::mouse_drag_event() moves the window itself
bool popout_drag_window(Screen *) { return false; }
#endif

bool is_popout_screen(const Screen *screen) {
    return dynamic_cast<const PopoutScreen *>(screen) != nullptr;
}

/// Window coordinates of a position given in nanogui's logical units
static Vector2i to_window_units(const Screen *screen, const Vector2i &p) {
#if defined(_WIN32) || defined(__linux__)
    if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND)
        return Vector2i(Vector2f(p) * screen->pixel_ratio());
#endif
    (void) screen;
    return p;
}

static Vector2i window_position(const Screen *screen) {
    Vector2i pos(0);
    if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND)
        glfwGetWindowPos(screen->glfw_window(), &pos[0], &pos[1]);
    return pos;
}

static void set_window_position(Screen *screen, const Vector2i &pos) {
    // Wayland does not let applications position their windows
    if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND)
        glfwSetWindowPos(screen->glfw_window(), pos.x(), pos.y());
}

static void show_popout(PopoutScreen *popout) {
    popout->set_visible(true);
#if defined(__APPLE__)
    attach_child_window_osx(popout->owner->glfw_window(), popout->glfw_window());
#endif
    popout->redraw();
}

static void hide_popout(PopoutScreen *popout) {
    popout->set_visible(false);
}

/// Move \c window from the screen \c owner into a new native window
static PopoutScreen *create_popout(Screen *owner, Window *window,
                                   std::string_view caption) {
    std::string title(window->title());
    Vector2i home_position = window->position(), home_size = window->size();

    // A popup gets a header to drag it by, named after its button
    if (window->has_popout_button() && title.empty())
        window->set_title(caption);
    window->set_popped_out(true);

    Vector2i size = PopoutScreen::content_size(window, owner->nvg_context());

    // No system frame: the window keeps its own header
    glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
    ref<PopoutScreen> popout = new PopoutScreen(owner, size, caption);
    glfwWindowHint(GLFW_DECORATED, GLFW_TRUE);
    popout->set_theme(owner->theme());
    popout->window = window;
    popout->title = title;
    popout->home_position = home_position;
    popout->home_size = home_size;

    ref<Window> keep = window;
    owner->remove_child(window);
    popout->add_child(window);

    window->set_visible(true);
    window->set_position(Vector2i(0));
    window->set_size(size);
    window->perform_layout(popout->nvg_context());

    owner->add_popout(popout.get());
    return popout.get();
}

/// Move the content of a popout back into the screen that it came from
static void dock_popout(PopoutScreen *popout) {
    Screen *owner = popout->owner;
    ref<Window> window = popout->window;

    hide_popout(popout);
    popout->remove_child(window.get());

    window->set_title(popout->title);
    window->set_popped_out(false);
    if (popout->button)
        static_cast<Popup *>(window.get())->set_detached(false);
    owner->add_child(window.get());
    window->set_position(popout->home_position);
    // Keep the old size, but grow if the content did meanwhile (e.g. new tabs)
    Vector2i needed = window->preferred_size(owner->nvg_context()),
             fixed = window->fixed_size();
    window->set_size(Vector2i(
        fixed.x() ? fixed.x() : std::max(needed.x(), popout->home_size.x()),
        fixed.y() ? fixed.y() : std::max(needed.y(), popout->home_size.y())));
    window->perform_layout(owner->nvg_context());

    if (popout->button) {
        window->set_visible(popout->button->pushed());
    } else {
        window->set_visible(true);
        window->request_focus();
    }
    owner->redraw();
}

/// Same effect as closing the native window: handled by popout_update()
static void request_return(Screen *popout) {
    glfwSetWindowShouldClose(popout->glfw_window(), GLFW_TRUE);
    glfwPostEmptyEvent();
}

/// Move a dialog into its own window, which is still to be placed and shown
static PopoutScreen *open_dialog(Screen *owner, Window *window) {
    std::string caption(window->title());
    PopoutScreen *popout = create_popout(owner, window, caption);
    popout->modal = window->modal();
    Color background = popout->theme()->m_window_fill_focused;
    background.w() = 1.f;
    popout->set_background(background);
    return popout;
}

void Window::popout() {
    Screen *owner = screen();
    if (!owner || parent() != owner)
        return;
    if (is_popout_screen(owner)) {
        request_return(owner);
        return;
    }

    ref<Window> self = this;
    async([owner, self]() mutable {
        Window *window = self.get();
        if (!screen_alive(owner) || owner->child_index(window) < 0)
            return;

        Vector2i inside = window->position();
        PopoutScreen *popout = open_dialog(owner, window);

        // Slightly offset from where it was, so that the move is visible
        set_window_position(popout, window_position(owner) +
            to_window_units(owner, inside + Vector2i(24)));
        show_popout(popout);
        window->request_focus();
        owner->redraw();
    });
    glfwPostEmptyEvent();
}

#if defined(__APPLE__)
void popout_drag_out(Window *window, const Vector2i &grab) {
    Screen *owner = window->screen();
    owner->cancel_drag();

    ref<Window> self = window;
    async([owner, self, grab]() mutable {
        Window *window = self.get();
        if (!screen_alive(owner) || owner->child_index(window) < 0 ||
            !left_button_down_osx())
            return;

        PopoutScreen *popout = open_dialog(owner, window);
        // Screen::cursor_pos_callback_event() shifts positions by (1, 2)
        follow_window = popout->glfw_window();
        follow_offset = grab + Vector2i(1, 2);
        set_window_position(popout, window_position(owner) +
                                    cursor_in_window(owner->glfw_window()) -
                                    follow_offset);
        show_popout(popout);
        window->request_focus();
        owner->redraw();
    });
    glfwPostEmptyEvent();
}
#endif

/// Find the popout that hosts \c window, if any
static PopoutScreen *hosting_popout(const Window *window) {
    for (auto kv : __nanogui_screens)
        if (kv.second == window->parent() && is_popout_screen(kv.second))
            return static_cast<PopoutScreen *>(kv.second);
    return nullptr;
}

void Popup::popout() {
    if (!m_button)
        return;
    if (PopoutScreen *popout = hosting_popout(this))
        request_return(popout);
    else
        popout_popup(m_button, true);
}

void popout_popup(PopupButton *button, bool by_user) {
    ref<PopupButton> self = button;
    async([self, by_user]() mutable {
        PopupButton *button = self.get();
        Popup *popup = button->popup();
        Screen *owner = dynamic_cast<Screen *>(popup->parent());
        // Already moved, or the button went away in the meantime
        if (!owner || !screen_alive(owner) || is_popout_screen(owner) ||
            owner->child_index(popup) < 0 || !button->pushed())
            return;

        popup->set_detached(true);
        PopoutScreen *popout = create_popout(owner, popup, button->caption());
        popout->button = button;
        popout->by_user = by_user;
        popout->set_background(popout->theme()->m_window_popup);
    });
    glfwPostEmptyEvent();
}

bool popout_blocks_input(Screen *screen, bool focus) {
    // A modal dialog blocks the other popouts of its screen as well
    if (auto *popout = dynamic_cast<PopoutScreen *>(screen); popout && !popout->modal)
        screen = popout->owner;

    const std::vector<ref<Screen>> &popouts = screen->popouts();
    for (auto it = popouts.rbegin(); it != popouts.rend(); ++it) {
        PopoutScreen *popout = static_cast<PopoutScreen *>(const_cast<Screen *>(it->get()));
        if (popout->modal && popout->visible()) {
            if (focus)
                glfwFocusWindow(popout->glfw_window());
            return true;
        }
    }
    return false;
}

/**
 * Show, position or dock the window of a popup according to the state of its
 * button. Returns false once the popout is no longer needed.
 */
static bool update_popup(PopoutScreen *popout) {
    PopupButton *button = popout->button.get();
    Screen *source = button->screen();

    bool close_requested = glfwWindowShouldClose(popout->glfw_window()),
         source_open = source && screen_alive(source) && source->visible(),
         // Its button came back inside, so it can show the popup there again
         came_home = !popout->by_user && source_open && !is_popout_screen(source);

    /* Closing the window docks a popup that was moved by hand. One that has
       to live outside can only be closed */
    bool close = !source_open || (close_requested && !popout->by_user);
    if (button->pushed() && close) {
        button->set_pushed(false);
        if (button->change_callback())
            button->change_callback()(false);
        if (source_open)
            source->redraw();
    }

    if (!button->pushed() || close_requested || came_home) {
        dock_popout(popout);
        return false;
    }

    button->popup()->set_visible(true);
    if (!popout->visible()) {
        const Popup *popup = static_cast<const Popup *>(popout->window.get());
        const Window *anchor = button->window();
        Vector2i pos = button->absolute_position();
        int left = anchor ? anchor->position().x() : pos.x(),
            right = anchor ? left + anchor->width() : pos.x() + button->width();

        Vector2i offset(popup->side() == Popup::Right
                            ? right + POPOUT_GAP
                            : left - POPOUT_GAP - popout->width(),
                        pos.y() + button->height() / 2 - popup->anchor_offset());

        set_window_position(popout, window_position(source) +
                                    to_window_units(source, offset));
        show_popout(popout);
        source->redraw();
    }
    return true;
}

void popout_update() {
#if defined(__APPLE__)
    follow_mouse();
#endif

    /* Pick out the owners first: destroying a popout unregisters its screen,
       which must not be looked at anymore afterwards */
    std::vector<Screen *> owners;
    for (auto kv : __nanogui_screens)
        if (!is_popout_screen(kv.second))
            owners.push_back(kv.second);

    for (Screen *owner : owners) {
        bool owner_open = owner->visible() &&
                          !glfwWindowShouldClose(owner->glfw_window());

        // Index by position: change callbacks may open further popouts
        for (size_t i = 0; i < owner->popouts().size(); ++i) {
            PopoutScreen *popout =
                static_cast<PopoutScreen *>(
                    const_cast<Screen *>(owner->popouts()[i].get()));

            bool keep = true;
            bool answered = popout->child_index(popout->window.get()) < 0;
            if (!owner_open || answered) {
                // The main window closed, or a dialog was answered
                hide_popout(popout);
                keep = false;
            } else if (popout->button) {
                keep = update_popup(popout);
            } else if (glfwWindowShouldClose(popout->glfw_window())) {
                dock_popout(popout);
                keep = false;
            }

            if (!keep) {
                owner->remove_popout(popout);
                --i;
                if (owner_open)
                    glfwFocusWindow(owner->glfw_window());
            }
        }
    }
}

NAMESPACE_END(nanogui)
