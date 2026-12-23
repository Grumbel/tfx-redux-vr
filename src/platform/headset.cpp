#include "headset.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef TFX_OPENXR
#include "platform/gl_functions.h"
#include <GL/glx.h>
// As in glfw3native.h, which would also require the Xrandr headers.
extern "C" {
Display *glfwGetX11Display(void);
GLXContext glfwGetGLXContext(GLFWwindow *window);
GLXWindow glfwGetGLXWindow(GLFWwindow *window);
}
#define XR_USE_PLATFORM_XLIB
#define XR_USE_GRAPHICS_API_OPENGL
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#endif // TFX_OPENXR

namespace tfx::platform {

#ifdef TFX_OPENXR
namespace {
int constexpr screen_pixels{1920};
double constexpr screen_distance{2};
double constexpr screen_width{2.4};
template<class T> T xr(XrStructureType const type) {
  T value{};
  value.type = type;
  return value;
}
vec3d game_axes(XrVector3f const &v) {
  return {v.x, -v.y, -v.z};
}
XrVector3f runtime_axes(vec3d const &v) {
  return {static_cast<float>(v.x), static_cast<float>(-v.y), static_cast<float>(-v.z)};
}
headset_pose game_pose(XrPosef const &pose) {
  // Turning both axes over negates the matching quaternion components.
  double const x{pose.orientation.x};
  double const y{-pose.orientation.y};
  double const z{-pose.orientation.z};
  double const w{pose.orientation.w};
  return {
    .rotation{1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w),
              2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w),
              2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)},
    .position{game_axes(pose.position)},
  };
}
} // anonymous namespace

struct headset::implementation {
  struct chain {
    XrSwapchain handle{XR_NULL_HANDLE};
    std::vector<XrSwapchainImageOpenGLKHR> images;
    vec2<int> size{0, 0};
  };
  GLFWwindow *host;
  decltype(&::glGetError) last_error{load_gl_function<decltype(&::glGetError)>("glGetError")};
  XrInstance instance{XR_NULL_HANDLE};
  XrSystemId system{XR_NULL_SYSTEM_ID};
  XrSession session{XR_NULL_HANDLE};
  XrSpace space{XR_NULL_HANDLE};
  int64_t format{0};
  std::array<chain, 2> eyes;
  chain flat;
  bool active{false};
  bool open{false};                                                            // Between begin and finish.
  bool shown{false};                                                           // The runtime wants pictures.
  bool located{false};
  bool centre{true};
  bool finished_since_check{false};
  bool screen_ready{false};
  double screen_aspect{1.6};
  XrTime display_time{0};
  std::array<XrView, 2> views{};
  bool eyes_painted{false};
  bool screen_requested{false};
  double origin_heading{0};
  headset_pose origin;
  headset_pose head;
  headset_coverage covered{{1, 1}, 1000};

  void check(XrResult const result, char const *const action) const {
    if(XR_SUCCEEDED(result)) return;
    std::array<char, XR_MAX_RESULT_STRING_SIZE> name{};
    if(instance == XR_NULL_HANDLE || XR_FAILED(xrResultToString(instance, result, name.data()))) {
      throw std::runtime_error{std::string{"OpenXR "} + action + " failed with code " + std::to_string(result)};
    }
    throw std::runtime_error{std::string{"OpenXR "} + action + " failed: " + name.data()};
  }
  void restore_context() const {
    // Some runtimes leave their own context current, or errors that the
    // game's next check would take for its own.
    if(glXGetCurrentContext() != glfwGetGLXContext(host)) glfwMakeContextCurrent(host);
    for(unsigned int count{0}; last_error && last_error() != GL_NO_ERROR && count != 16; ++count) {}
  }
  explicit implementation(GLFWwindow *const window) : host{window} {
    try {
      connect();
    } catch(...) {
      release();
      throw;
    }
  }
  ~implementation() {
    release();
  }
  void release() {
    if(session != XR_NULL_HANDLE) xrDestroySession(session);                   // Also releases its spaces and swapchains.
    if(instance != XR_NULL_HANDLE) xrDestroyInstance(instance);
    session = XR_NULL_HANDLE;
    instance = XR_NULL_HANDLE;
    restore_context();
  }
  void connect() {
    if(glfwGetPlatform() != GLFW_PLATFORM_X11) throw std::runtime_error{"VR needs an X11 or XWayland display"};
    auto description{xr<XrInstanceCreateInfo>(XR_TYPE_INSTANCE_CREATE_INFO)};
    std::string{"TFX Redux"}.copy(description.applicationInfo.applicationName, XR_MAX_APPLICATION_NAME_SIZE - 1);
    description.applicationInfo.applicationVersion = 1;
    description.applicationInfo.apiVersion = XR_API_VERSION_1_0;
    char const *const extension{XR_KHR_OPENGL_ENABLE_EXTENSION_NAME};
    description.enabledExtensionCount = 1;
    description.enabledExtensionNames = &extension;
    if(auto const result{xrCreateInstance(&description, &instance)}; XR_FAILED(result)) {
      instance = XR_NULL_HANDLE;
      throw std::runtime_error{"cannot reach an OpenXR runtime (code " + std::to_string(result) + "); start SteamVR or another runtime first, and see docs/vr.md if it is running"};
    }
    auto properties{xr<XrInstanceProperties>(XR_TYPE_INSTANCE_PROPERTIES)};
    check(xrGetInstanceProperties(instance, &properties), "runtime query");
    auto wanted{xr<XrSystemGetInfo>(XR_TYPE_SYSTEM_GET_INFO)};
    wanted.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    auto const found{xrGetSystem(instance, &wanted, &system)};
    if(found == XR_ERROR_FORM_FACTOR_UNAVAILABLE) throw std::runtime_error{std::string{properties.runtimeName} + " has no headset connected"};
    check(found, "headset search");
    PFN_xrGetOpenGLGraphicsRequirementsKHR requirements_of{nullptr};
    check(xrGetInstanceProcAddr(instance, "xrGetOpenGLGraphicsRequirementsKHR", reinterpret_cast<PFN_xrVoidFunction *>(&requirements_of)), "OpenGL support");
    auto requirements{xr<XrGraphicsRequirementsOpenGLKHR>(XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_KHR)};
    check(requirements_of(instance, system, &requirements), "OpenGL requirements");
    GLint major{0};
    GLint minor{0};
    auto const integer{load_gl_function<decltype(&::glGetIntegerv)>("glGetIntegerv")};
    integer(GL_MAJOR_VERSION, &major);
    integer(GL_MINOR_VERSION, &minor);
    if(XR_MAKE_VERSION(major, minor, 0) < requirements.minApiVersionSupported) {
      throw std::runtime_error{"the headset needs OpenGL " + std::to_string(XR_VERSION_MAJOR(requirements.minApiVersionSupported)) + "." + std::to_string(XR_VERSION_MINOR(requirements.minApiVersionSupported))};
    }
    auto binding{xr<XrGraphicsBindingOpenGLXlibKHR>(XR_TYPE_GRAPHICS_BINDING_OPENGL_XLIB_KHR)};
    binding.xDisplay = glfwGetX11Display();
    binding.glxContext = glfwGetGLXContext(host);
    binding.glxDrawable = glfwGetGLXWindow(host);
    // GLFW does not reveal the configuration it chose; ask the context.
    int configuration{0};
    glXQueryContext(binding.xDisplay, binding.glxContext, GLX_FBCONFIG_ID, &configuration);
    std::array const attributes{GLX_FBCONFIG_ID, configuration, 0};
    int matches{0};
    auto *const configurations{glXChooseFBConfig(binding.xDisplay, DefaultScreen(binding.xDisplay), attributes.data(), &matches)};
    if(!configurations || !matches) throw std::runtime_error{"cannot identify the window's OpenGL configuration"};
    binding.glxFBConfig = configurations[0];
    XFree(configurations);
    int visual{0};
    glXGetFBConfigAttrib(binding.xDisplay, binding.glxFBConfig, GLX_VISUAL_ID, &visual);
    binding.visualid = static_cast<uint32_t>(visual);
    auto creation{xr<XrSessionCreateInfo>(XR_TYPE_SESSION_CREATE_INFO)};
    creation.next = &binding;
    creation.systemId = system;
    check(xrCreateSession(instance, &creation, &session), "session creation");
    auto reference{xr<XrReferenceSpaceCreateInfo>(XR_TYPE_REFERENCE_SPACE_CREATE_INFO)};
    reference.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
    reference.poseInReferenceSpace.orientation.w = 1;
    check(xrCreateReferenceSpace(session, &reference, &space), "tracking space");
    uint32_t count{0};
    check(xrEnumerateSwapchainFormats(session, 0, &count, nullptr), "image formats");
    std::vector<int64_t> formats(count);
    check(xrEnumerateSwapchainFormats(session, count, &count, formats.data()), "image formats");
    if(std::ranges::find(formats, int64_t{GL_SRGB8_ALPHA8}) == formats.end()) throw std::runtime_error{"the headset offers no eight-bit sRGB images"};
    format = GL_SRGB8_ALPHA8;
    std::array<XrViewConfigurationView, 2> sizes{xr<XrViewConfigurationView>(XR_TYPE_VIEW_CONFIGURATION_VIEW), xr<XrViewConfigurationView>(XR_TYPE_VIEW_CONFIGURATION_VIEW)};
    check(xrEnumerateViewConfigurationViews(instance, system, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &count, sizes.data()), "eye sizes");
    for(auto &eye : eyes) eye = create({static_cast<int>(sizes[0].recommendedImageRectWidth), static_cast<int>(sizes[0].recommendedImageRectHeight)});
    flat = create({screen_pixels, screen_pixels * 5 / 8});
    std::cout << "Headset: " << properties.runtimeName << ", " << eyes[0].size.x << " by " << eyes[0].size.y << " pixels per eye" << std::endl;
    restore_context();
  }
  chain create(vec2<int> const &size) const {
    auto wanted{xr<XrSwapchainCreateInfo>(XR_TYPE_SWAPCHAIN_CREATE_INFO)};
    wanted.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
    wanted.format = format;
    wanted.sampleCount = 1;
    wanted.width = static_cast<uint32_t>(size.x);
    wanted.height = static_cast<uint32_t>(size.y);
    wanted.faceCount = 1;
    wanted.arraySize = 1;
    wanted.mipCount = 1;
    chain result;
    result.size = vec2<int>{size};
    check(xrCreateSwapchain(session, &wanted, &result.handle), "image creation");
    uint32_t count{0};
    check(xrEnumerateSwapchainImages(result.handle, 0, &count, nullptr), "image list");
    result.images.resize(count, xr<XrSwapchainImageOpenGLKHR>(XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR));
    check(xrEnumerateSwapchainImages(result.handle, count, &count, reinterpret_cast<XrSwapchainImageBaseHeader *>(result.images.data())), "image list");
    return result;
  }
  void paint(chain const &target, std::function<void(unsigned int)> const &painter) const {
    uint32_t index{0};
    check(xrAcquireSwapchainImage(target.handle, nullptr, &index), "image acquisition");
    auto wait{xr<XrSwapchainImageWaitInfo>(XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO)};
    wait.timeout = XR_INFINITE_DURATION;
    check(xrWaitSwapchainImage(target.handle, &wait), "image wait");
    restore_context();
    painter(target.images.at(index).image);
    check(xrReleaseSwapchainImage(target.handle, nullptr), "image release");
    restore_context();
  }
  void poll() {
    for(;;) {
      auto event{xr<XrEventDataBuffer>(XR_TYPE_EVENT_DATA_BUFFER)};
      auto const result{xrPollEvent(instance, &event)};
      check(result, "event");
      if(result != XR_SUCCESS) break;
      if(event.type == XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING) centre = true;
      if(event.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) throw std::runtime_error{"the OpenXR runtime closed"};
      if(event.type != XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) continue;
      switch(reinterpret_cast<XrEventDataSessionStateChanged const &>(event).state) {
      case XR_SESSION_STATE_READY: {
        auto start{xr<XrSessionBeginInfo>(XR_TYPE_SESSION_BEGIN_INFO)};
        start.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
        check(xrBeginSession(session, &start), "session start");
        active = true;
        break;
      }
      case XR_SESSION_STATE_STOPPING:
        check(xrEndSession(session), "session end");
        active = shown = open = false;
        break;
      case XR_SESSION_STATE_EXITING:
      case XR_SESSION_STATE_LOSS_PENDING:
        // The user closed the game from the headset: act on it like the window's button.
        active = shown = open = false;
        glfwSetWindowShouldClose(host, GLFW_TRUE);
        break;
      default:
        break;
      }
    }
    restore_context();
  }
  void locate() {
    auto request{xr<XrViewLocateInfo>(XR_TYPE_VIEW_LOCATE_INFO)};
    request.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    request.displayTime = display_time;
    request.space = space;
    auto status{xr<XrViewState>(XR_TYPE_VIEW_STATE)};
    uint32_t count{0};
    std::array<XrView, 2> latest{xr<XrView>(XR_TYPE_VIEW), xr<XrView>(XR_TYPE_VIEW)};
    check(xrLocateViews(session, &request, &status, 2, &count, latest.data()), "head tracking");
    if(count != 2 || !(status.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT)) return; // Keep the last pose.
    if(!(status.viewStateFlags & XR_VIEW_STATE_POSITION_VALID_BIT) && located) {
      for(size_t i{0}; i != latest.size(); ++i) latest[i].pose.position = views[i].pose.position;
    }
    views = latest;
    if(centre) {
      auto const pose{game_pose(views[0].pose)};
      auto const forward{pose.rotation * vec3d{0, 0, 1}};
      double const heading{std::atan2(forward.x, forward.z)};
      origin_heading = heading;
      origin.rotation = mat3d{std::cos(heading), 0.0, -std::sin(heading), 0.0, 1.0, 0.0, std::sin(heading), 0.0, std::cos(heading)};
      origin.position = (game_axes(views[0].pose.position) + game_axes(views[1].pose.position)) / 2;
      centre = false;
    }
    located = true;
  }
  headset_pose relative(XrPosef const &pose) const {
    auto const world{game_pose(pose)};
    auto const back{origin.rotation.transpose()};
    return {
      .rotation{back * world.rotation},
      .position{back * (world.position - origin.position)},
    };
  }
  std::optional<headset_frame> begin() {
    if(!active) return {};
    if(!open) {
      auto timing{xr<XrFrameState>(XR_TYPE_FRAME_STATE)};
      check(xrWaitFrame(session, nullptr, &timing), "frame wait");
      check(xrBeginFrame(session, nullptr), "frame start");
      open = true;
      eyes_painted = screen_requested = false;
      display_time = timing.predictedDisplayTime;
      shown = timing.shouldRender == XR_TRUE;
      locate();
      restore_context();
    }
    headset_frame frame;
    frame.visible = shown && located;
    if(!located) return frame;
    for(size_t i{0}; i != views.size(); ++i) {
      auto const &fov{views[i].fov};
      frame.eyes[i] = {
        .pose{relative(views[i].pose)},
        .low{std::tan(static_cast<double>(fov.angleLeft)), -std::tan(static_cast<double>(fov.angleUp))},
        .high{std::tan(static_cast<double>(fov.angleRight)), -std::tan(static_cast<double>(fov.angleDown))},
      };
    }
    // The head looks midway between canted displays.
    auto const middle{[&](unsigned int const column){
      vec3d axis{0, 0, 0};
      axis[column] = 1;
      auto const sum{frame.eyes[0].pose.rotation * axis + frame.eyes[1].pose.rotation * axis};
      return sum / sum.length();
    }};
    auto const forward{middle(2)};
    auto across{middle(0)};
    across = across - forward * across.dot(forward);
    across = across / across.length();
    auto const down{forward.cross(across)};
    head.rotation = mat3d{across.x, across.y, across.z, down.x, down.y, down.z, forward.x, forward.y, forward.z};
    head.position = (frame.eyes[0].pose.position + frame.eyes[1].pose.position) / 2;
    covered = cover_eyes(head, frame.eyes, eyes[0].size.x);
    return frame;
  }
  void finish() {
    if(!open) return;
    std::array<XrCompositionLayerProjectionView, 2> projections;
    for(size_t i{0}; i != projections.size(); ++i) {
      projections[i] = xr<XrCompositionLayerProjectionView>(XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW);
      projections[i].pose = views[i].pose;
      projections[i].fov = views[i].fov;
      projections[i].subImage.swapchain = eyes[i].handle;
      projections[i].subImage.imageRect.extent = {eyes[i].size.x, eyes[i].size.y};
    }
    auto world{xr<XrCompositionLayerProjection>(XR_TYPE_COMPOSITION_LAYER_PROJECTION)};
    world.space = space;
    world.viewCount = 2;
    world.views = projections.data();
    auto quad{xr<XrCompositionLayerQuad>(XR_TYPE_COMPOSITION_LAYER_QUAD)};
    quad.space = space;
    quad.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    quad.subImage.swapchain = flat.handle;
    quad.subImage.imageRect.extent = {flat.size.x, flat.size.y};
    quad.pose.orientation = {0, static_cast<float>(-std::sin(origin_heading / 2)), 0, static_cast<float>(std::cos(origin_heading / 2))};
    quad.pose.position = runtime_axes(origin.position + origin.rotation * vec3d{0, 0, screen_distance});
    quad.size = {static_cast<float>(screen_width), static_cast<float>(screen_width / screen_aspect)};
    std::vector<XrCompositionLayerBaseHeader const *> layers;
    if(shown && located && eyes_painted) layers.push_back(reinterpret_cast<XrCompositionLayerBaseHeader const *>(&world));
    if(shown && located && screen_requested && screen_ready) layers.push_back(reinterpret_cast<XrCompositionLayerBaseHeader const *>(&quad));
    auto end{xr<XrFrameEndInfo>(XR_TYPE_FRAME_END_INFO)};
    end.displayTime = display_time;
    end.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    end.layerCount = static_cast<uint32_t>(layers.size());
    end.layers = layers.data();
    open = false;
    finished_since_check = true;
    check(xrEndFrame(session, &end), "frame submission");
    restore_context();
  }
};

headset::headset(GLFWwindow *const host) : state{std::make_unique<implementation>(host)} {}
headset::~headset() = default;
void headset::poll() {
  state->poll();
}
bool headset::running() const {
  return state->active;
}
bool headset::showing() const {
  return state->active && state->shown && state->located;
}
headset_pose const &headset::head() const {
  return state->head;
}
headset_coverage const &headset::coverage() const {
  return state->covered;
}
vec2<int> const &headset::eye_size() const {
  return state->eyes[0].size;
}
void headset::recentre() {
  state->centre = true;
}
std::optional<headset_frame> headset::begin() {
  return state->begin();
}
void headset::eye(unsigned int const index, std::function<void(unsigned int)> const &paint) {
  state->paint(state->eyes.at(index), paint);
  if(index == 1) state->eyes_painted = true;
}
void headset::finish() {
  state->finish();
}
void headset::screen(double const aspect, std::function<void(unsigned int, vec2<int> const &)> const &paint) {
  auto const frame{state->begin()};
  if(!frame) return;
  if(frame->visible) {
    state->paint(state->flat, [&](unsigned int const texture){paint(texture, state->flat.size);});
    state->screen_aspect = aspect;
    state->screen_ready = state->screen_requested = true;
  }
  state->finish();
}
void headset::keep_screen() {
  if(state->active && !state->finished_since_check && state->begin()) {
    state->screen_requested = true;
    state->finish();
  }
  state->finished_since_check = false;
}

#else // TFX_OPENXR

struct headset::implementation {
  headset_pose head;
  headset_coverage covered;
  vec2<int> size;
};
headset::headset(GLFWwindow *) {
  throw std::runtime_error{"this build has no VR support; it needs Linux, X11 and the OpenXR loader"};
}
headset::~headset() = default;
void headset::poll() {}
bool headset::running() const {
  return false;
}
bool headset::showing() const {
  return false;
}
headset_pose const &headset::head() const {
  return state->head;
}
headset_coverage const &headset::coverage() const {
  return state->covered;
}
vec2<int> const &headset::eye_size() const {
  return state->size;
}
void headset::recentre() {}
std::optional<headset_frame> headset::begin() {
  return {};
}
void headset::eye(unsigned int, std::function<void(unsigned int)> const &) {}
void headset::finish() {}
void headset::screen(double, std::function<void(unsigned int, vec2<int> const &)> const &) {}
void headset::keep_screen() {}

#endif // TFX_OPENXR

} // namespace tfx::platform
