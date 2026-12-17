/*
    nanogui/window.h -- Top-level window widget

    NanoGUI was developed by Wenzel Jakob <wenzel.jakob@epfl.ch>.
    The widget drawing code is based on the NanoVG demo application
    by Mikko Mononen.

    All rights reserved. Use of this source code is governed by a
    BSD-style license that can be found in the LICENSE.txt file.
*/
/** \file */

#pragma once

#include <nanogui/widget.h>

NAMESPACE_BEGIN(nanogui)

class Button;

/**
 * \class Window window.h nanogui/window.h
 *
 * \brief Top-level window widget.
 */
class NANOGUI_EXPORT Window : public Widget {
    friend class Popup;
public:
    Window(Widget *parent, std::string_view title = "Untitled");

    /// Return the window title
    std::string_view title() const { return m_title; }
    /// Set the window title
    void set_title(std::string_view title) { m_title = title; preferred_size_changed(); }

    /// Is this a model dialog?
    bool modal() const { return m_modal; }
    /// Set whether or not this is a modal dialog
    void set_modal(bool modal) { m_modal = modal; }

    /// Return the panel used to house window buttons
    Widget *button_panel();

    /// Dispose the window
    void dispose();

    /**
     * \brief Move the window into its own native window
     *
     * It can then be dragged outside of the main window. A modal window keeps
     * blocking input to the screen it came from. Takes effect at the next main
     * loop iteration and requires the loop started by \ref run().
     */
    virtual void popout();

    /**
     * \brief Show a button at the top right which calls \ref popout()
     *
     * Outside, the same button moves the window back to where it was.
     */
    void set_popout_button(bool value);
    /// Internal: switch the button between popping out and returning
    void set_popped_out(bool value);
    /// Was a pop-out button added to this window?
    bool has_popout_button() const { return m_popout_button != nullptr; }

    /// Center the window in the current \ref Screen
    void center();

    /// Draw the window
    virtual void draw(NVGcontext *ctx) override;
    /// Handle mouse enter/leave events
    virtual bool mouse_enter_event(const Vector2i &p, bool enter) override;
    /// Handle window drag events
    virtual bool mouse_drag_event(const Vector2i &p, const Vector2i &rel, int button, int modifiers) override;
    /// Handle mouse events recursively and bring the current window to the top
    virtual bool mouse_button_event(const Vector2i &p, int button, bool down, int modifiers) override;
    /// Accept scroll events and propagate them to the widget under the mouse cursor
    virtual bool scroll_event(const Vector2i &p, const Vector2f &rel, int flags) override;
    /// Invoke the associated layout generator to properly place child widgets, if any
    virtual void perform_layout(NVGcontext *ctx) override;
protected:
    /// Compute the preferred size of the widget
    virtual Vector2i preferred_size_impl(NVGcontext *ctx) const override;
    /// Internal helper function to maintain nested window position values; overridden in \ref Popup
    virtual void refresh_relative_placement();
    /// Height reserved for the pop-out button of a window without a title bar
    int popout_strip() const;
protected:
    std::string m_title;
    Widget *m_button_panel;
    bool m_modal;
    bool m_drag;
    /// Where the header was grabbed, relative to the window's position
    Vector2i m_drag_grab = Vector2i(0);
    Button *m_popout_button = nullptr;
};

NAMESPACE_END(nanogui)
