#pragma once

#include <memory>
#include "platform/image_presenter.h"
#include "render/camera.h"
#include "render/draw_list.h"
#include "render/framebuffer.h"

namespace tfx::platform {

// Prototype hardware renderer. Draws a recorded scene and its horizon into a
// palette-index image. The window's context must be current for every call.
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
  void finish() const;
};

} // namespace tfx::platform
