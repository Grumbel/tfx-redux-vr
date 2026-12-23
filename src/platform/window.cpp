#include "window.h"
#include "platform/joysticks.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include "render/view_settings.h"

namespace tfx::platform {
namespace {
// Modal menus borrow GLFW's user pointer, independently of wheel delivery.
std::unordered_map<GLFWwindow *, vec2d> wheel_offsets;
// Menus use GLFW's user pointer for their own input state.
std::unordered_map<GLFWwindow *, window *> window_instances;
struct display_area {
  vec2<int> position;
  vec2<int> size;
};
display_area viewport(int const width, int const height, vec2<int> const &size, bool const integer_scale = true) {
  double const available{std::min(width / static_cast<double>(size.x), height / static_cast<double>(size.y))};
  double const fit{integer_scale && available >= 1 ? std::floor(available) : available};
  vec2<int> const fitted{std::max(1, static_cast<int>(size.x * fit)), std::max(1, static_cast<int>(size.y * fit))};
  return {
    .position{(width - fitted.x) / 2, (height - fitted.y) / 2},
    .size{vec2<int>{fitted}},
  };
}
bool opengl_es_only{false};
bool headset_wanted{false};
void report_error(int const code, char const *const message) {
  std::cerr << "ERROR: GLFW " << code << ": " << message << std::endl;
}
void request_context(graphics_api const api) {
  bool const embedded{api == graphics_api::opengl_es};
  glfwWindowHint(GLFW_CLIENT_API, embedded ? GLFW_OPENGL_ES_API : GLFW_OPENGL_API);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, embedded ? 0 : 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, embedded ? GLFW_OPENGL_ANY_PROFILE : GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, embedded ? GLFW_FALSE : GLFW_TRUE); // Required by macOS.
}
} // anonymous namespace

void require_opengl_es() {
  opengl_es_only = true;
}

void require_headset() {
  headset_wanted = true;
}

glfw_runtime::glfw_runtime() {
  glfwSetErrorCallback(report_error);
  // OpenXR runtimes share OpenGL images through X11, also under Wayland.
  if(headset_wanted && glfwPlatformSupported(GLFW_PLATFORM_X11)) glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
  if(!glfwInit()) throw std::runtime_error{"GLFW could not initialise a desktop display"};
  watch_joysticks();
}
glfw_runtime::~glfw_runtime() {
  glfwTerminate();
}

window::window(unsigned int const scale, vec2<int> const &size, bool const follow, bool const fullscreen)
  : handle{nullptr, glfwDestroyWindow},
    render_size{size},
    follow_window{follow} {
  /// Match Darker's floating-window sizing and nearest-neighbour presentation; only the final CPU image uses OpenGL
  bool const automatic{scale == 0};
  bool const compositor_sizing{automatic && !fullscreen && glfwGetPlatform() == GLFW_PLATFORM_WAYLAND};
  glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
  glfwWindowHint(GLFW_AUTO_ICONIFY, GLFW_FALSE);
  glfwWindowHint(GLFW_MAXIMIZED, compositor_sizing ? GLFW_TRUE : GLFW_FALSE);
  auto const initial_scale{static_cast<int>(scale ? scale : 2)};
  // Query the work area using a small hidden window before requesting a
  // potentially much larger render size; the texture is independent of it.
  auto const create{[&](graphics_api const requested){
    request_context(requested);
    handle.reset(glfwCreateWindow((automatic || follow_window ? render::screen_width : size.x) * initial_scale, (automatic || follow_window ? render::screen_height : size.y) * initial_scale, "TFX Redux — scene inspection", nullptr, nullptr));
    return handle != nullptr;
  }};
  api = opengl_es_only ? graphics_api::opengl_es : graphics_api::opengl;
  if(opengl_es_only) {
    create(api);
  } else {
    // Some drivers only offer ES. Report the desktop failure if neither works.
    glfwSetErrorCallback(nullptr);
    if(!create(api)) {
      char const *description{nullptr};
      auto const code{glfwGetError(&description)};
      std::string const message{description ? description : "unknown error"};
      api = graphics_api::opengl_es;
      if(!create(api)) report_error(code, message.c_str());
    }
    glfwSetErrorCallback(report_error);
  }
  if(!handle) throw std::runtime_error{opengl_es_only ? "cannot create the TFX window; it needs OpenGL ES 3.0" : "cannot create the TFX window; it needs OpenGL 3.3 or OpenGL ES 3.0"};
  if(automatic && glfwGetPlatform() != GLFW_PLATFORM_WAYLAND) {
    if(auto *monitor{glfwGetPrimaryMonitor()}) {
      int x{0};
      int y{0};
      int width{0};
      int height{0};
      int left{0};
      int top{0};
      int right{0};
      int bottom{0};
      glfwGetMonitorWorkarea(monitor, &x, &y, &width, &height);
      glfwGetWindowFrameSize(handle.get(), &left, &top, &right, &bottom);
      auto const fitted{follow_window ? display_area{{0, 0}, {std::max(1, width - left - right), std::max(1, height - top - bottom)}} : viewport(std::max(1, width - left - right), std::max(1, height - top - bottom), size)};
      glfwSetWindowSize(handle.get(), fitted.size.x, fitted.size.y);
      glfwSetWindowPos(handle.get(), x + left + fitted.position.x, y + top + fitted.position.y);
    }
  }
  // Wayland creates the shell role when shown; it needs that role before fullscreen.
  if(fullscreen && glfwGetPlatform() != GLFW_PLATFORM_WAYLAND) set_fullscreen(true);
  glfwShowWindow(handle.get());
  if(fullscreen && glfwGetPlatform() == GLFW_PLATFORM_WAYLAND) set_fullscreen(true);
  if(compositor_sizing) {
    int width{0};
    int height{0};
    glfwGetWindowSize(handle.get(), &width, &height);
    glfwRestoreWindow(handle.get());
    auto const deadline{glfwGetTime() + 1};
    while(glfwGetWindowAttrib(handle.get(), GLFW_MAXIMIZED) && glfwGetTime() < deadline) glfwWaitEventsTimeout(.01);
    auto const fitted{follow_window ? display_area{{0, 0}, {width, height}} : viewport(width, height, size)};
    glfwSetWindowSize(handle.get(), fitted.size.x, fitted.size.y);
  }
  glfwMakeContextCurrent(handle.get());
  glfwSwapInterval(1);
  presenter.emplace(api);
  if(headset_wanted) {
    if(api == graphics_api::opengl_es) throw std::runtime_error{"VR needs desktop OpenGL"};
    goggles = std::make_unique<headset>(handle.get());
  }
  wheel_offsets.emplace(handle.get(), vec2d{0, 0});
  glfwSetScrollCallback(handle.get(), [](GLFWwindow *target, double x, double y){
    if(auto entry{wheel_offsets.find(target)}; entry != wheel_offsets.end()) entry->second += vec2d{x, y};
  });
  window_instances.emplace(handle.get(), this);
  glfwSetKeyCallback(handle.get(), dispatch_key);
  glfwSetMouseButtonCallback(handle.get(), [](GLFWwindow *target, int button, int action, int){
    if(action == GLFW_PRESS && (button == GLFW_MOUSE_BUTTON_LEFT || button == GLFW_MOUSE_BUTTON_RIGHT)
        && glfwGetInputMode(target, GLFW_CURSOR) == GLFW_CURSOR_DISABLED) window_instances.at(target)->captured_click = true;
  });
  glfwSetWindowFocusCallback(handle.get(), [](GLFWwindow *const target, int const focused){
    if(!focused) {
      window_instances.at(target)->captured_click = false;
      glfwSetInputMode(target, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
  });
}

window::~window() {
  wheel_offsets.erase(handle.get());
  window_instances.erase(handle.get());
}
GLFWwindow *window::get() const {
  return handle.get();
}
bool window::focused() const {
  return glfwGetWindowAttrib(handle.get(), GLFW_FOCUSED) == GLFW_TRUE;
}
graphics_api window::graphics() const {
  return api;
}
vec2d window::take_scroll() {
  return std::exchange(wheel_offsets.at(handle.get()), vec2d{0, 0});
}
bool window::take_captured_click() {
  return std::exchange(captured_click, false);
}
GLFWkeyfun window::set_key_callback(GLFWkeyfun const callback) {
  return std::exchange(key_callback, callback);
}
bool window::key_down(int const key) const {
  if(key == GLFW_KEY_ENTER && fullscreen_keys[0]) return false;
  if(key == GLFW_KEY_KP_ENTER && fullscreen_keys[1]) return false;
  return glfwGetKey(handle.get(), key) == GLFW_PRESS;
}
void window::dispatch_key(GLFWwindow *const host, int const key, int const scan, int const action, int const modifiers) {
  auto &self{*window_instances.at(host)};
  if(key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) {
    auto &consumed{self.fullscreen_keys[key == GLFW_KEY_ENTER ? 0u : 1u]};
    if(action == GLFW_PRESS && (modifiers & GLFW_MOD_ALT)) {
      consumed = true;
      self.set_fullscreen(glfwGetWindowMonitor(host) == nullptr);
      return;
    }
    if(consumed) {
      if(action == GLFW_RELEASE) consumed = false;
      return;
    }
  }
  if(self.key_callback) self.key_callback(host, key, scan, action, modifiers);
}
void window::set_fullscreen(bool const enabled) {
  auto *const host{handle.get()};
  if(enabled == (glfwGetWindowMonitor(host) != nullptr)) return;
  if(!enabled) {
    glfwSetWindowMonitor(host, nullptr, windowed_position.x, windowed_position.y, windowed_size.x, windowed_size.y, GLFW_DONT_CARE);
    if(windowed_maximized) glfwMaximizeWindow(host);
    return;
  }
  auto *monitor{glfwGetPrimaryMonitor()};
  glfwGetWindowSize(host, &windowed_size.x, &windowed_size.y);
  windowed_maximized = glfwGetWindowAttrib(host, GLFW_MAXIMIZED) == GLFW_TRUE;
  if(glfwGetPlatform() != GLFW_PLATFORM_WAYLAND) {
    glfwGetWindowPos(host, &windowed_position.x, &windowed_position.y);
    int count{0};
    auto **monitors{glfwGetMonitors(&count)};
    int64_t best_overlap{0};
    for(int i{0}; i < count; ++i) {
      auto const *mode{glfwGetVideoMode(monitors[i])};
      if(!mode) continue;
      int x{0};
      int y{0};
      glfwGetMonitorPos(monitors[i], &x, &y);
      auto const width{std::max(0, std::min(windowed_position.x + windowed_size.x, x + mode->width) - std::max(windowed_position.x, x))};
      auto const height{std::max(0, std::min(windowed_position.y + windowed_size.y, y + mode->height) - std::max(windowed_position.y, y))};
      int64_t const overlap{static_cast<int64_t>(width) * height};
      if(overlap > best_overlap) {
        monitor = monitors[i];
        best_overlap = overlap;
      }
    }
  }
  if(monitor) {
    if(auto const *mode{glfwGetVideoMode(monitor)}) {
      glfwSetWindowMonitor(host, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
    }
  }
}
bool window::poll() {
  glfwPollEvents();
  if(goggles) {
    goggles->poll();
    pace();
    goggles->keep_screen();
  }
  return !glfwWindowShouldClose(handle.get());
}
std::optional<vec2d> window::cursor_coordinates() const {
  int width{0};
  int height{0};
  int framebuffer_width{0};
  int framebuffer_height{0};
  glfwGetWindowSize(handle.get(), &width, &height);
  glfwGetFramebufferSize(handle.get(), &framebuffer_width, &framebuffer_height);
  if(width <= 0 || height <= 0 || framebuffer_width <= 0 || framebuffer_height <= 0) return {};
  double x{0};
  double y{0};
  glfwGetCursorPos(handle.get(), &x, &y);
  auto const area{viewport(framebuffer_width, framebuffer_height, source_size, !follow_window)};
  x = x * framebuffer_width / width - area.position.x;
  y = y * framebuffer_height / height - (framebuffer_height - area.position.y - area.size.y);
  render::interface_layout const layout{source_size};
  return (vec2d{x * source_size.x / area.size.x, y * source_size.y / area.size.y} - layout.offset) / layout.scale;
}
std::optional<vec2<int16_t>> window::cursor_position() const {
  auto const position{cursor_coordinates()};
  if(!position || position->x < 0 || position->y < 0 || position->x >= render::screen_width || position->y >= render::screen_height) return {};
  return vec2<int16_t>{*position};
}
void window::title(std::string const &text) {
  glfwSetWindowTitle(handle.get(), text.c_str());
}
vec2<int> const &window::resolution() const {
  if(follow_window) {
    int width{0};
    int height{0};
    glfwGetFramebufferSize(handle.get(), &width, &height);
    if(width > 0 && height > 0) {
      render::framebuffer::pixel_count({width, height});
      render_size = {width, height};
    }
  }
  return render_size;
}
void window::configure(vec2<int> const &size, bool const automatic, std::optional<unsigned int> const scale) {
  render::framebuffer::pixel_count(size);
  if(scale && *scale > 16) throw std::invalid_argument{"window scale must be 0..16"};
  render_size = vec2<int>{size};
  follow_window = automatic;
  if(!scale || glfwGetWindowMonitor(handle.get())) return;
  if(*scale) {
    glfwRestoreWindow(handle.get());
    auto const base{automatic ? vec2<int>{render::screen_width, render::screen_height} : vec2<int>{size}};
    glfwSetWindowSize(handle.get(), base.x * static_cast<int>(*scale), base.y * static_cast<int>(*scale));
  } else if(glfwGetPlatform() == GLFW_PLATFORM_WAYLAND) {
    // The compositor chooses the work area and monitor; Wayland does not
    // expose window positions. Automatic rendering follows its size event.
    glfwMaximizeWindow(handle.get());
  } else {
    glfwRestoreWindow(handle.get());
    int x{0};
    int y{0};
    int width{0};
    int height{0};
    glfwGetWindowPos(handle.get(), &x, &y);
    glfwGetWindowSize(handle.get(), &width, &height);
    auto *monitor{glfwGetPrimaryMonitor()};
    int count{0};
    auto **monitors{glfwGetMonitors(&count)};
    for(int i{0}; i < count; ++i) {
      int mx{0};
      int my{0};
      int mw{0};
      int mh{0};
      glfwGetMonitorWorkarea(monitors[i], &mx, &my, &mw, &mh);
      if(x + width / 2 >= mx && x + width / 2 < mx + mw && y + height / 2 >= my && y + height / 2 < my + mh) {
        monitor = monitors[i];
        break;
      }
    }
    if(!monitor) return;
    int left{0};
    int top{0};
    int right{0};
    int bottom{0};
    glfwGetMonitorWorkarea(monitor, &x, &y, &width, &height);
    glfwGetWindowFrameSize(handle.get(), &left, &top, &right, &bottom);
    width = std::max(1, width - left - right);
    height = std::max(1, height - top - bottom);
    auto const fitted{automatic ? display_area{{0, 0}, {width, height}} : viewport(width, height, size)};
    glfwSetWindowSize(handle.get(), fitted.size.x, fitted.size.y);
    glfwSetWindowPos(handle.get(), x + left + fitted.position.x, y + top + fitted.position.y);
  }
}
void window::pace() {
  // The headset sets the pace while it runs; waiting for the monitor as well
  // would hold it back.
  bool const wait{!goggles->running()};
  if(wait != waits_for_display) glfwSwapInterval(wait ? 1 : 0);
  waits_for_display = wait;
}
vec2<int> window::framebuffer_size() const {
  vec2<int> size{0, 0};
  glfwGetFramebufferSize(handle.get(), &size.x, &size.y);
  return size;
}
void window::swap() {
  glfwSwapBuffers(handle.get());
}
void window::present_frame(render::framebuffer const &image, render::palette const &colours) {
  image.colourise(colours, display_pixels);
  present(display_pixels, image.size);
}
void window::present(std::span<render::rgba_pixel const> const pixels, vec2<int> const &size) {
  if(pixels.size() != static_cast<size_t>(size.x) * static_cast<size_t>(size.y)) throw std::invalid_argument{"display pixels do not match their resolution"};
  source_size = vec2<int>{size};
  int width{0};
  int height{0};
  glfwGetFramebufferSize(handle.get(), &width, &height);
  if(width <= 0 || height <= 0) return;
  auto const area{viewport(width, height, source_size, !follow_window)};
  presenter->upload(pixels, size);
  if(goggles) {
    goggles->screen(size.x / static_cast<double>(size.y), [&](unsigned int const texture, vec2<int> const &target){
      presenter->draw_to(texture, target);
    });
  }
  presenter->draw({width, height}, area.position, area.size);
  glfwSwapBuffers(handle.get());
}

} // namespace tfx::platform
