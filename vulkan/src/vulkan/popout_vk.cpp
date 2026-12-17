#include <nanogui/common.h>

#if NANOGUI_VULKAN_BACKEND

#include <nanogui/popout.h>
#include <nanogui/screen.h>
#include <nanogui/window.h>
#include <nanogui/popup.h>
#include <nanogui/button.h>
#include <nanogui/entypo.h>
#include <GLFW/glfw3.h>
#include <nanovg.h>
#if defined(__APPLE__)
#  define GLFW_EXPOSE_NATIVE_COCOA
#  include <GLFW/glfw3native.h>
#elif defined(_WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <dwmapi.h>
#  pragma comment(lib, "dwmapi.lib")
#  define GLFW_EXPOSE_NATIVE_WIN32
#  include <GLFW/glfw3native.h>
#endif
#include <algorithm>
#include <memory>
#include <utility>
#include <vector>
#include "popout_target.h"

NAMESPACE_BEGIN(nanogui)

namespace elm { extern Screen *active_scr; /* screen.cpp */ }

#if defined(__APPLE__)
extern bool left_button_down_osx(); /* darwin.mm */
extern void attach_child_window_osx(void *nsparent, void *nschild); /* darwin.mm */
#endif

namespace {

/* The window is transparent, so give the modal and its popups the backdrop they
 * have in the main window; their fills are slightly translucent. */
class PopOutScreen : public Screen {
public:
  PopOutScreen(const Vector2i &size, const std::string &caption)
    : Screen(size, caption, false) {}

  void draw(NVGcontext *ctx) override {
    for (auto child : children()) {
      Window *window = Window::cast(child);
      if (!window)
        continue;
      window->refreshRelativePlacement(); /* popups follow their owner */
      if (!window->visible() || Popup::cast(child))
        continue; /* popups keep their own shape; nothing is painted behind them */
      nvgBeginPath(ctx);
      nvgRect(ctx, window->position().x(), window->position().y(),
              window->size().x(), window->size().y());
      nvgFillColor(ctx, background());
      nvgFill(ctx);
    }
    Screen::draw(ctx);
  }
};

/* Room kept around the modal inside the OS window for its popups (colour picker,
 * combo lists...). With it the window never has to resize when a popup opens,
 * which is what tears; the unused margin is cut away by the window shape. */
#if defined(_WIN32)
const Vector2i kPopupReserve(720, 420); /* fits popups nested several levels deep */
#else
const Vector2i kPopupReserve(0, 0);
#endif

struct PopOut {
  ref<Screen> screen;
  ref<Window> window;
  ref<Button> button;
  GLFWwindow *glfw = nullptr;
  internal::RenderTarget *target = nullptr;
  /* State to restore when the window returns to the main screen */
  Vector2i home;
  Theme::WindowDraggable draggable;
  bool canResize = true;
  bool closeRequested = false;
  std::vector<int> shape;          /* last window shape applied (Windows) */
  bool target_transparent = false; /* the swapchain itself is see-through */
};

std::vector<std::unique_ptr<PopOut>> popouts;
std::vector<std::pair<ref<Window>, ref<Button>>> requests;
std::vector<std::pair<ref<Window>, ref<Button>>> popoutable; /* every window with a pop-out button */

const char *const popoutButtonId = "#popout_button";

#if defined(__APPLE__)
/* A popped out window that still follows the mouse, because the drag that pulled
 * it out of the main window has not ended. */
GLFWwindow *followWindow = nullptr;
Vector2i followOffset = Vector2i::Zero(); /* cursor relative to its top left */
#endif

/* A disposed window keeps its parent pointer (removeChild does not clear it),
 * so ask the screen for its children instead. */
bool attached(Screen &screen, Window *window) { return screen.childIndex(window) >= 0; }

PopOut *popout_of(GLFWwindow *w) { return static_cast<PopOut *>(glfwGetWindowUserPointer(w)); }

using ThemeList = std::vector<std::pair<Widget *, ref<Theme>>>;

void collect_themes(Widget *w, ThemeList &themes) {
  themes.emplace_back(w, w->theme());
  for (auto child : w->children())
    collect_themes(child, themes);
}

/* Reparent a widget. addChild would otherwise replace the theme of the whole
 * subtree with the destination screen's, losing per-window themes. */
void move_to(Widget *w, Screen *to) {
  ThemeList themes;
  collect_themes(w, themes);
  to->addChild(to->childCount(), w);
  for (auto &t : themes) /* parents come first, as setTheme recurses */
    t.first->setTheme(t.second.get());
}

/* Move a window together with the popups it owns, which are its siblings. */
void move_window(Window *window, Screen *from, Screen *to) {
  std::vector<Widget *> moving{ window };
  for (size_t i = 0; i < moving.size(); ++i) {
    for (auto child : from->children()) {
      Popup *popup = Popup::cast(child);
      if (!popup || std::find(moving.begin(), moving.end(), child) != moving.end())
        continue;
      Widget *owner = popup->parentWindow();
      Widget *root = moving[i];
      if (owner && (owner == root || root->isMyChildRecursive(owner)))
        moving.push_back(child);
    }
  }
  from->resetInputState();
  for (auto w : moving)
    move_to(w, to);
}

/* Without an OS title bar the modal's own header moves the window. Presses on
 * its buttons or collapse icon still go to the widgets. */
bool start_header_drag(PopOut &po) {
#if defined(__APPLE__) || defined(_WIN32)
  double x, y;
  glfwGetCursorPos(po.glfw, &x, &y);
  Vector2i p = Vector2i((int) x, (int) y) - Vector2i(1, 2); /* as Screen does */
  Window *window = po.window.get();
  const int header = window->getHeaderHeight();
  const Vector2i rel = p - window->position();
  if (rel.y() < 0 || rel.y() >= header || rel.x() < header || po.screen->findWidget(p) != window)
    return false;
#if defined(__APPLE__)
  followWindow = po.glfw; /* update_popouts moves it from here on */
  followOffset = Vector2i((int) x, (int) y);
#else
  /* Hand the press to the OS as a caption drag. */
  ReleaseCapture();
  SendMessageW(glfwGetWin32Window(po.glfw), WM_NCLBUTTONDOWN, HTCAPTION, 0);
#endif
  return true;
#else
  (void) po;
  return false;
#endif
}

void install_callbacks(PopOut &po) {
  GLFWwindow *w = po.glfw;
  glfwSetWindowUserPointer(w, &po);
  glfwSetCursorPosCallback(w, [](GLFWwindow *w, double x, double y) {
    popout_of(w)->screen->cursorPosCallbackEvent(x, y);
  });
  glfwSetMouseButtonCallback(w, [](GLFWwindow *w, int button, int action, int mods) {
    PopOut *po = popout_of(w);
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS && start_header_drag(*po))
      return;
    po->screen->mouseButtonCallbackEvent(button, action, mods);
  });
  glfwSetKeyCallback(w, [](GLFWwindow *w, int key, int scancode, int action, int mods) {
    popout_of(w)->screen->keyCallbackEvent(key, scancode, action, mods);
  });
  glfwSetCharCallback(w, [](GLFWwindow *w, unsigned int codepoint) {
    popout_of(w)->screen->charCallbackEvent(codepoint);
  });
  glfwSetScrollCallback(w, [](GLFWwindow *w, double x, double y) {
    popout_of(w)->screen->scrollCallbackEvent(x, y);
  });
  glfwSetFramebufferSizeCallback(w, [](GLFWwindow *w, int width, int height) {
    PopOut *po = popout_of(w);
    po->screen->resizeCallbackEvent(width, height);
    internal::invalidate_target(po->target);
  });
  glfwSetWindowCloseCallback(w, [](GLFWwindow *w) { popout_of(w)->closeRequested = true; });

  Screen *screen = po.screen.get();
  screen->setResizeHwHandler([w](Screen *, Vector2i &size, Vector2i &fbsize) {
    glfwGetFramebufferSize(w, &fbsize.x(), &fbsize.y());
    glfwGetWindowSize(w, &size.x(), &size.y());
  });
  screen->initClipboardSetHandler([w](std::string text) { glfwSetClipboardString(w, text.c_str()); });
  screen->initClipboardGetHandler([w]() -> std::string {
    const char *text = glfwGetClipboardString(w);
    return text ? text : "";
  });
  screen->initHwCursorSetter([w](intptr_t cursor) { glfwSetCursor(w, (GLFWcursor *)cursor); });
}

void pop_out(Screen &main, GLFWwindow *mainWindow, Window *window, Button *button) {
  auto po = std::make_unique<PopOut>();
  po->window = window;
  po->button = button;
  po->home = window->position();
  po->draggable = window->draggableFlag();
  po->canResize = window->canResize();

  Vector2i size = window->size() + 2 * kPopupReserve, origin;
  glfwGetWindowPos(mainWindow, &origin.x(), &origin.y());
  std::string title = window->title().empty() ? std::string("Untitled") : window->title();

  glfwDefaultWindowHints();
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE); /* sized to fit its contents */
#if defined(__APPLE__) || defined(_WIN32)
  glfwWindowHint(GLFW_DECORATED, GLFW_FALSE); /* the modal's header is the title bar */
#endif
#if defined(__APPLE__)
#ifdef GLFW_TRANSPARENT_FRAMEBUFFER
  glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);
#endif
#endif
  po->glfw = glfwCreateWindow(size.x(), size.y(), title.c_str(), nullptr, nullptr);
  glfwDefaultWindowHints();
  if (!po->glfw)
    return;
  glfwSetWindowPos(po->glfw, origin.x() + po->home.x() - kPopupReserve.x(),
                   origin.y() + po->home.y() - kPopupReserve.y());

  Screen *active = elm::active_scr; /* the Screen constructor takes this over */
  po->screen = new PopOutScreen(size, title);
  elm::active_scr = active;
  po->screen->Widget::setTheme(main.theme()); /* Screen hides this overload */
  po->screen->setBackground(main.background());
  po->screen->setPixelRatio(main.pixelRatio());
#if defined(__APPLE__)
  attach_child_window_osx(glfwGetCocoaWindow(mainWindow), glfwGetCocoaWindow(po->glfw));
#endif
  install_callbacks(*po);
  po->target = internal::create_target(po->glfw);
  po->target_transparent = internal::target_is_transparent(po->target);
  po->screen->resizeCallbackEvent(size.x(), size.y());

  button->setIcon(ENTYPO_ICON_LOGIN);
  button->setTooltip("Return to the main window");
  move_window(window, &main, po->screen.get());
  window->setPosition(kPopupReserve);
  /* The OS title bar moves it now. */
  window->setDraggable(Theme::WindowDraggable::dgFixed);
  window->setCanResize(false);

  popouts.push_back(std::move(po));
}

void restore(Screen &main, PopOut &po) {
  Window *window = po.window.get();
  if (attached(*po.screen, window)) { /* not disposed meanwhile */
    move_window(window, po.screen.get(), &main);
    window->setPosition(po.home);
    window->setDraggable(po.draggable);
    window->setCanResize(po.canResize);
    po.button->setIcon(ENTYPO_ICON_POPUP);
    po.button->setTooltip("Open in its own window");
  }
  internal::destroy_target(po.target);
  glfwDestroyWindow(po.glfw);
}

/* Popups open beside their window, so grow the OS window to keep them visible. */
void fit_to_contents(PopOut &po) {
  /* Settle popup placement first so the size and shape below match what is drawn. */
  for (auto child : po.screen->children())
    if (Window *w = Window::cast(child))
      w->refreshRelativePlacement();

  Vector2i need = po.window->position() + po.window->size() + kPopupReserve;
  for (auto child : po.screen->children())
    if (child->visible() && Popup::cast(child))
      need = need.cwiseMax(child->position() + child->size());

  Vector2i current;
  glfwGetWindowSize(po.glfw, &current.x(), &current.y());
  if (need.x() > 0 && need.y() > 0 && !(need == current))
    glfwSetWindowSize(po.glfw, need.x(), need.y());

#if defined(_WIN32)
  /* No alpha swapchain on this driver: shape the OS window to the modal plus its
   * open popups so nothing else is drawn or clickable. Done after the resize. */
  if (!po.target_transparent) {
    std::vector<int> rects = { po.window->position().x(), po.window->position().y(),
                               po.window->size().x(), po.window->size().y() };
    for (auto child : po.screen->children())
      if (child->visible() && Popup::cast(child))
        for (int v : { child->position().x(), child->position().y(), child->size().x(), child->size().y() })
          rects.push_back(v);
    if (rects != po.shape) {
      HRGN rgn = CreateRectRgn(0, 0, 0, 0);
      for (size_t i = 0; i + 3 < rects.size(); i += 4) {
        HRGN r = CreateRectRgn(rects[i], rects[i + 1], rects[i] + rects[i + 2], rects[i + 1] + rects[i + 3]);
        CombineRgn(rgn, rgn, r, RGN_OR);
        DeleteObject(r);
      }
      SetWindowRgn(glfwGetWin32Window(po.glfw), rgn, FALSE); /* the OS owns rgn now */
      po.shape = rects;
    }
  }
#endif
}

void draw(PopOut &po) {
  fit_to_contents(po);
  internal::begin_target(po.target);
  sample::clear_frame(po.screen->background());
  po.screen->drawAll();
  sample::present_frame(nullptr);
  internal::end_target(po.target);
}

} // namespace

namespace sample {

void make_popoutable(Window *window) {
  if (window->buttonPanel()->findWidget(popoutButtonId))
    return;
  Button *button = new Button(window->buttonPanel());
  button->setId(popoutButtonId);
  button->setCaption(""); /* icon only; the default caption is "Untitled" */
  button->setIcon(ENTYPO_ICON_POPUP);
  button->setTooltip("Open in its own window");
  /* Only queue the request: the widget tree must not change mid-event. */
  button->setCallback([window, button] { requests.emplace_back(window, button); });
  if (Screen *screen = window->screen())
    screen->needPerformLayout(window);
  popoutable.emplace_back(window, button);
}

void update_popouts(Screen &main, WindowHandle mainWindow) {
  /* Forget windows that have been closed, such as dismissed dialogs. */
  popoutable.erase(std::remove_if(popoutable.begin(), popoutable.end(), [&](auto &pw) {
    Window *window = pw.first.get();
    if (attached(main, window))
      return false;
    for (auto &po : popouts)
      if (attached(*po->screen, window))
        return false;
    return true;
  }), popoutable.end());

#if defined(_WIN32) || defined(__APPLE__)
  /* Dragging a modal's header out of the main window pops it out and carries on
   * dragging it as its own window. */
  {
    GLFWwindow *mw = (GLFWwindow *) mainWindow;
    double cx, cy;
    int ww, wh;
    glfwGetCursorPos(mw, &cx, &cy);
    glfwGetWindowSize(mw, &ww, &wh);
    static Vector2i grab = Vector2i::Zero(); /* where in the header it was grabbed */
    static bool grabbing = false;
    bool dragging = false;
    if (glfwGetMouseButton(mw, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS) {
      for (auto &pw : popoutable) {
        if (pw.first->parent() != &main || !pw.first->isDraggingHeader())
          continue;
        dragging = true;
        if (!grabbing) {
          grab = Vector2i((int) cx, (int) cy) - pw.first->position();
          grabbing = true;
        }
        /* The main window keeps the modal inside itself, so it stops at the edge
         * while the cursor keeps going. Judge by where the modal would be without
         * that, and pop it out as soon as it is dragged a little past the edge. */
        const int slack = 12;
        const Vector2i want = Vector2i((int) cx, (int) cy) - grab;
        const Vector2i msize = pw.first->size();
        const bool pastEdge = want.x() < -slack || want.y() < -slack ||
                              want.x() + msize.x() > ww + slack ||
                              want.y() + msize.y() > wh + slack;
        if (!pastEdge)
          break;
        pop_out(main, mw, pw.first.get(), pw.second.get());
        if (!popouts.empty() && popouts.back()->window.get() == pw.first.get()) {
          /* Put the modal under the cursor at the same grab point, so the window
           * does not lag behind the cursor and then jump to it. */
          int wx = 0, wy = 0;
          glfwGetWindowPos(mw, &wx, &wy);
          const Vector2i at(wx + (int) cx, wy + (int) cy); /* the cursor, in screen coordinates */
          const Vector2i offset = Vector2i(
            std::max(0, std::min(grab.x(), pw.first->size().x())),
            std::max(0, std::min(grab.y(), pw.first->size().y())));
          glfwSetWindowPos(popouts.back()->glfw,
                           at.x() - offset.x() - kPopupReserve.x(),
                           at.y() - offset.y() - kPopupReserve.y());
#if defined(__APPLE__)
          followOffset = offset + kPopupReserve;
#endif
        }
        if (!popouts.empty() && popouts.back()->window.get() == pw.first.get()) {
#if defined(__APPLE__)
          /* AppKit cannot take over a press made in another window without the
           * window jumping, so move it ourselves until the button is let go. */
          followWindow = popouts.back()->glfw;
#else
          /* The new window must own the mouse and be active before Windows will
           * start moving it, otherwise the user has to grab it a second time. */
          HWND hwnd = glfwGetWin32Window(popouts.back()->glfw);
          /* Windows runs the move in a loop that blocks this thread, so everything
           * that must be on screen during the drag has to be drawn first: the new
           * window's content, and the main window without the modal. */
          for (int i = 0; i < 2; ++i) {
            draw(*popouts.back());
            DwmFlush();
          }
          sample::clear_frame(main.background());
          main.drawAll();
          sample::present_frame(mainWindow);
          POINT cur;
          GetCursorPos(&cur);
          ReleaseCapture();
          SetForegroundWindow(hwnd);
          SetActiveWindow(hwnd);
          SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, MAKELPARAM(cur.x, cur.y));
#endif
        }
        break;
      }
    }
    if (!dragging)
      grabbing = false;
  }
#if defined(__APPLE__)
  if (followWindow) {
    const bool open = std::any_of(popouts.begin(), popouts.end(),
                                  [](const auto &po) { return po->glfw == followWindow; });
    if (open && left_button_down_osx()) {
      /* Cursor positions stay valid for the main window wherever the cursor is. */
      GLFWwindow *mw = (GLFWwindow *) mainWindow;
      double cx, cy;
      int wx, wy;
      glfwGetCursorPos(mw, &cx, &cy);
      glfwGetWindowPos(mw, &wx, &wy);
      glfwSetWindowPos(followWindow, wx + (int) cx - followOffset.x(), wy + (int) cy - followOffset.y());
    } else {
      followWindow = nullptr;
    }
  }
#endif
#endif
  /* The button toggles: pop out from the main screen, return from a popout. */
  for (auto &r : requests) {
    if (r.first->parent() == &main)
      pop_out(main, (GLFWwindow *)mainWindow, r.first.get(), r.second.get());
    else
      for (auto &po : popouts)
        if (po->window.get() == r.first.get())
          po->closeRequested = true;
  }
  requests.clear();

  for (auto it = popouts.begin(); it != popouts.end();) {
    PopOut &po = **it;
    if (po.closeRequested || !attached(*po.screen, po.window.get())) {
      restore(main, po);
      it = popouts.erase(it);
    } else {
      draw(po);
      ++it;
    }
  }
}

void close_popouts(Screen &main) {
  for (auto &po : popouts)
    restore(main, *po);
  popouts.clear();
  requests.clear();
  popoutable.clear();
}

std::vector<Screen *> popout_screens() {
  std::vector<Screen *> result;
  for (auto &po : popouts)
    result.push_back(po->screen.get());
  return result;
}

} // namespace sample
NAMESPACE_END(nanogui)

#endif // NANOGUI_VULKAN_BACKEND
