#pragma once

#include <memory>
#include <span>
#include "render/framebuffer.h"

namespace tfx::platform {

struct gl_functions;

enum class graphics_api {
  opengl,
  opengl_es
};

// Draws the finished CPU image with OpenGL 3.3 core or OpenGL ES 3.0.
// The window's context must be current for construction, use and destruction.
class image_presenter {
private:
  std::unique_ptr<gl_functions const> gl;
  unsigned int program{0};
  unsigned int vertex_array{0};
  unsigned int texture{0};
  unsigned int framebuffer{0};
  vec2<int> texture_size{0, 0};

public:
  explicit image_presenter(graphics_api api);
  ~image_presenter();
  image_presenter(image_presenter const &) = delete;
  image_presenter &operator=(image_presenter const &) = delete;
  void upload(std::span<render::rgba_pixel const> pixels, vec2<int> const &size);
  // The area is measured from the framebuffer's lower left corner; the rest is black.
  void draw(vec2<int> const &framebuffer_size, vec2<int> const &position, vec2<int> const &size) const;
  // Fills another texture instead of the window.
  void draw_to(unsigned int target, vec2<int> const &size);
};

} // namespace tfx::platform
