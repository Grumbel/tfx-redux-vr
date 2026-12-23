#include "image_presenter.h"
#include <stdexcept>
#include "platform/gl_functions.h"

namespace tfx::platform {
namespace {
// Texture row zero is the top of the image.
char constexpr vertex_source[]{R"(
out vec2 texture_position;
void main() {
  vec2 corner = vec2(float(gl_VertexID >> 1), float(gl_VertexID & 1));
  texture_position = corner;
  gl_Position = vec4(corner.x * 2.0 - 1.0, 1.0 - corner.y * 2.0, 0.0, 1.0);
}
)"};
char constexpr fragment_source[]{R"(
uniform sampler2D image;
in vec2 texture_position;
out vec4 colour;
void main() {
  colour = vec4(texture(image, texture_position).rgb, 1.0);
}
)"};
} // anonymous namespace

image_presenter::image_presenter(graphics_api const api)
  : gl{std::make_unique<gl_functions const>()} {
  // An error here closes the window, and its context releases any partial objects.
  program = gl->link(api, vertex_source, fragment_source);
  gl->UseProgram(program);
  gl->Uniform1i(gl->GetUniformLocation(program, "image"), 0);
  // The corners come from gl_VertexID, but core contexts still need an array object.
  gl->GenVertexArrays(1, &vertex_array);
  gl->GenTextures(1, &texture);
  gl->BindTexture(GL_TEXTURE_2D, texture);
  gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  gl->Disable(GL_DITHER);
  if(gl->GetError() != GL_NO_ERROR) throw std::runtime_error{"cannot prepare the TFX display"};
}

image_presenter::~image_presenter() {
  gl->DeleteFramebuffers(1, &framebuffer);
  gl->DeleteTextures(1, &texture);
  gl->DeleteVertexArrays(1, &vertex_array);
  gl->DeleteProgram(program);
}

void image_presenter::upload(std::span<render::rgba_pixel const> const pixels, vec2<int> const &size) {
  gl->BindTexture(GL_TEXTURE_2D, texture);
  if(texture_size != size) {
    gl->TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size.x, size.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    if(gl->GetError() != GL_NO_ERROR) throw std::runtime_error{"cannot allocate the display resolution"};
    texture_size = vec2<int>{size};
    return;
  }
  gl->TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, size.x, size.y, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
}

void image_presenter::draw_to(unsigned int const target, vec2<int> const &size) {
  if(!framebuffer) gl->GenFramebuffers(1, &framebuffer);
  gl->BindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  gl->FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
  draw(size, {0, 0}, size);
  gl->BindFramebuffer(GL_FRAMEBUFFER, 0);
}

void image_presenter::draw(vec2<int> const &framebuffer_size, vec2<int> const &position, vec2<int> const &size) const {
  gl->Viewport(0, 0, framebuffer_size.x, framebuffer_size.y);
  gl->ClearColor(0, 0, 0, 1);
  gl->Clear(GL_COLOR_BUFFER_BIT);
  gl->Viewport(position.x, position.y, size.x, size.y);
  gl->UseProgram(program);
  gl->BindVertexArray(vertex_array);
  gl->ActiveTexture(GL_TEXTURE0);
  gl->BindTexture(GL_TEXTURE_2D, texture);
  gl->DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

} // namespace tfx::platform
