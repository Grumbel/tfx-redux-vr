#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <vector>
#include "platform/image_presenter.h"
#include "render/camera.h"
#include "render/draw_list.h"
#include "render/framebuffer.h"

namespace tfx::platform {

// Prototype hardware renderer. Draws a recorded scene and its horizon into a
// palette-index image. The window's context must be current for every call.
// One eye, relative to the camera that recorded the scene. Axes are x right,
// y down and z forward; the limits are the tangents of its asymmetric lens.
struct eye_view {
  mat3d rotation;
  vec3d position{0, 0, 0};
  vec2d low{-1, -1};
  vec2d high{1, 1};
};
// The original 320 by 200 interface and the HUD, seen at infinity so that the
// symbols stay on their targets for both eyes.
struct optical_layer {
  mat3d axes;                                                                  // From the recording camera to the layer.
  vec2d origin;
  double focal_distance;
  bool interface{false};
  bool symbols{false};
  std::optional<std::array<vec3d, 6>> glass;                                   // Its corners, from the recording camera.
};

class gpu_scene {
private:
  std::unique_ptr<gl_functions const> gl;
  unsigned int scene_program{0};
  unsigned int horizon_program{0};
  unsigned int vertex_array{0};
  unsigned int empty_array{0};
  unsigned int vertex_buffer{0};
  unsigned int index_buffer{0};
  unsigned int framebuffer{0};
  unsigned int image{0};
  unsigned int depth{0};
  unsigned int page_texture{0};
  unsigned int remap_texture{0};
  unsigned int overlay_texture{0};
  vec2<int> size{0, 0};
  std::vector<std::span<uint8_t const>> uploaded_pages;
  unsigned int noise_seed{0};
  // Direct colour for headsets. Fixed screen patterns would differ between the
  // eyes, so stippled faces are blended instead, with antialiased edges.
  struct colour_target {
    unsigned int scene_program{0};
    unsigned int horizon_program{0};
    unsigned int layer_program{0};
    unsigned int palette{0};
    unsigned int interface{0};
    unsigned int symbols{0};
    unsigned int samples{0};
    unsigned int smooth_framebuffer{0};
    unsigned int plain_framebuffer{0};
    vec2<int> size{0, 0};
    vec2<int> symbol_size{0, 0};
  } colour;
  graphics_api api;
  struct lens;
  void prepare_colour();
  void bind_scene(unsigned int program, lens const &optics, mat3d const &rotation, vec3d const &position, double far_distance);
  void draw_horizon(unsigned int program, lens const &optics, render::camera const &view, mat3d const &rotation, int16_t ground_phase);
  void elements(size_t first, size_t count) const;
  void resize(vec2<int> const &dimensions);

public:
  explicit gpu_scene(graphics_api api);
  ~gpu_scene();
  gpu_scene(gpu_scene const &) = delete;
  gpu_scene &operator=(gpu_scene const &) = delete;
  // Upload once, then draw any number of views of the same frame.
  void upload(render::draw_list const &list);
  // The eye offset is in camera space; it moves the viewpoint without re-recording.
  void draw(render::draw_list const &list, render::camera const &view, int16_t ground_phase, vec2<int> const &dimensions, vec3f const &eye = {0, 0, 0});
  void read(render::framebuffer &target) const;
  void upload_colours(render::palette const &colours);
  // The interface needs coverage; the symbols are the vector HUD's light.
  void upload_interface(render::framebuffer const &interface, std::span<uint8_t const> symbols, vec2<int> const &symbol_size);
  // Paints an sRGB texture whose first row is the bottom one, as OpenXR expects.
  void draw_eye(render::draw_list const &list, render::camera const &view, eye_view const &eye, int16_t ground_phase, std::span<optical_layer const> layers, unsigned int texture, vec2<int> const &dimensions);
  // Copies the eye just painted to the window, cropped to its shape.
  void mirror(vec2<int> const &window_size) const;
  void finish() const;
};

} // namespace tfx::platform
