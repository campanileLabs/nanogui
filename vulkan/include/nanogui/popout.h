/*
    nanogui/popout.h -- Move a Window widget into its own OS window.

    Vulkan backend only. All functions must be called from the main thread.
*/
/** \file */

#pragma once

#include <nanogui/common.h>
#include <vector>

NAMESPACE_BEGIN(nanogui)

class Screen;
class Window;

namespace sample {

/// Add a title bar button that moves \c window into its own OS window and back.
/// Does nothing if \c window already has one.
void NANOGUI_EXPORT make_popoutable(Window *window);

/// Handle pop-out / close requests and draw the popped out windows. Call once per frame.
void NANOGUI_EXPORT update_popouts(Screen &main, WindowHandle mainWindow);

/// Return every popped out window to \c main. Call before \c main is destroyed.
void NANOGUI_EXPORT close_popouts(Screen &main);

/// Screens of the popped out windows, for looking up widgets that moved there
NANOGUI_EXPORT std::vector<Screen *> popout_screens();

} // namespace sample
NAMESPACE_END(nanogui)
