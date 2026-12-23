#include "image_presenter.h"
#include <array>
#include <stdexcept>
#include <string>
// The prototypes only supply types. Every function is loaded through GLFW, as
// Windows does not export them and the ES driver may be a separate library.
#define GL_GLEXT_PROTOTYPES
#define GLFW_INCLUDE_GLCOREARB
#include <GLFW/glfw3.h>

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
template<class T> T load(char const *const name) {
  auto const address{glfwGetProcAddress(name)};
  if(!address) throw std::runtime_error{std::string{"the OpenGL driver has no "} + name};
  return reinterpret_cast<T>(address);
}
} // anonymous namespace

struct image_presenter::functions {
#define TFX_GL_FUNCTION(name) decltype(&::gl##name) name{load<decltype(&::gl##name)>("gl" #name)}
  TFX_GL_FUNCTION(ActiveTexture);
  TFX_GL_FUNCTION(AttachShader);
  TFX_GL_FUNCTION(BindTexture);
  TFX_GL_FUNCTION(BindVertexArray);
  TFX_GL_FUNCTION(Clear);
  TFX_GL_FUNCTION(ClearColor);
  TFX_GL_FUNCTION(CompileShader);
  TFX_GL_FUNCTION(CreateProgram);
  TFX_GL_FUNCTION(CreateShader);
  TFX_GL_FUNCTION(DeleteProgram);
  TFX_GL_FUNCTION(DeleteShader);
  TFX_GL_FUNCTION(DeleteTextures);
  TFX_GL_FUNCTION(DeleteVertexArrays);
  TFX_GL_FUNCTION(Disable);
  TFX_GL_FUNCTION(DrawArrays);
  TFX_GL_FUNCTION(GenTextures);
  TFX_GL_FUNCTION(GenVertexArrays);
  TFX_GL_FUNCTION(GetError);
  TFX_GL_FUNCTION(GetProgramInfoLog);
  TFX_GL_FUNCTION(GetProgramiv);
  TFX_GL_FUNCTION(GetShaderInfoLog);
  TFX_GL_FUNCTION(GetShaderiv);
  TFX_GL_FUNCTION(GetUniformLocation);
  TFX_GL_FUNCTION(LinkProgram);
  TFX_GL_FUNCTION(ShaderSource);
  TFX_GL_FUNCTION(TexImage2D);
  TFX_GL_FUNCTION(TexParameteri);
  TFX_GL_FUNCTION(TexSubImage2D);
  TFX_GL_FUNCTION(Uniform1i);
  TFX_GL_FUNCTION(UseProgram);
  TFX_GL_FUNCTION(Viewport);
#undef TFX_GL_FUNCTION

  unsigned int compile(GLenum const stage, char const *const header, char const *const source) const {
    auto const shader{CreateShader(stage)};
    std::array const sources{header, source};
    ShaderSource(shader, static_cast<GLsizei>(sources.size()), sources.data(), nullptr);
    CompileShader(shader);
    GLint compiled{GL_FALSE};
    GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if(compiled == GL_TRUE) return shader;
    std::array<char, 1024> log{};
    GetShaderInfoLog(shader, static_cast<GLsizei>(log.size()), nullptr, log.data());
    throw std::runtime_error{std::string{"cannot compile the display shader: "} + log.data()};
  }
};

image_presenter::image_presenter(graphics_api const api)
  : gl{std::make_unique<functions const>()} {
  auto const *const header{api == graphics_api::opengl_es ? "#version 300 es\nprecision highp float;\n" : "#version 330 core\n"};
  // An error here closes the window, and its context releases any partial objects.
  auto const vertex{gl->compile(GL_VERTEX_SHADER, header, vertex_source)};
  auto const fragment{gl->compile(GL_FRAGMENT_SHADER, header, fragment_source)};
  program = gl->CreateProgram();
  gl->AttachShader(program, vertex);
  gl->AttachShader(program, fragment);
  gl->LinkProgram(program);
  gl->DeleteShader(vertex);
  gl->DeleteShader(fragment);
  GLint linked{GL_FALSE};
  gl->GetProgramiv(program, GL_LINK_STATUS, &linked);
  if(linked != GL_TRUE) {
    std::array<char, 1024> log{};
    gl->GetProgramInfoLog(program, static_cast<GLsizei>(log.size()), nullptr, log.data());
    throw std::runtime_error{std::string{"cannot link the display shader: "} + log.data()};
  }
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
