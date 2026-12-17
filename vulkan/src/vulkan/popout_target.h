/* Internal: lets popout_vk.cpp render into additional OS windows with the same
 * clear_frame / present_frame path as the main window. */
#pragma once

#include <nanogui/common.h>

struct GLFWwindow;

NAMESPACE_BEGIN(nanogui)
namespace internal {

struct RenderTarget;

RenderTarget *create_target(GLFWwindow *window);
void destroy_target(RenderTarget *target);
/* True if the window composites with per-pixel alpha (nothing needs masking). */
bool target_is_transparent(RenderTarget *target);
/* Call between begin_target and end_target to draw into the target. */
void begin_target(RenderTarget *target);
void end_target(RenderTarget *target);
/* The target's framebuffer size changed; rebuild before the next frame. */
void invalidate_target(RenderTarget *target);

} // namespace internal
NAMESPACE_END(nanogui)
