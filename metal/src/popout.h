/*
    src/popout.h -- internal interface for windows that live in their own
    native top-level window (see Window::popout())
*/

#pragma once

#include <nanogui/screen.h>
#include <nanogui/popupbutton.h>

NAMESPACE_BEGIN(nanogui)

/// Is \c screen the native window of a popped out dialog or popup?
extern bool is_popout_screen(const Screen *screen);

/**
 * Move the popup of \c button into its own native window (deferred). \c by_user
 * is set when its pop-out button was pressed, and unset when it has to move
 * because the button that opens it sits in a popout itself.
 */
extern void popout_popup(PopupButton *button, bool by_user);

/**
 * If a modal popout blocks input to \c screen, return true. When \c focus is
 * set, also bring the blocking window to the front.
 */
extern bool popout_blocks_input(Screen *screen, bool focus);

/// Show, hide and destroy popout windows. Called once per main loop iteration
extern void popout_update();

/**
 * Let the window system drag the native window of \c screen, following the
 * mouse button that is being pressed. Returns false where that is unsupported.
 */
extern bool popout_drag_window(Screen *screen);

#if defined(__APPLE__)
/**
 * Pop out a dialog whose header is being dragged past the edge of the main
 * window, and let it carry on following the mouse (deferred). \c grab is the
 * cursor position relative to the dialog.
 */
extern void popout_drag_out(Window *window, const Vector2i &grab);
#endif

NAMESPACE_END(nanogui)
