#pragma once

// Private to the OpenGL translation units: selects GLFW's core-profile header.
#include <array>
#include <stdexcept>
#include <string>
#include "platform/image_presenter.h"
// The prototypes only supply types. Every function is loaded through GLFW, as
// Windows does not export them and the ES driver may be a separate library.
#define GL_GLEXT_PROTOTYPES
#define GLFW_INCLUDE_GLCOREARB
#include <GLFW/glfw3.h>

namespace tfx::platform {

template<class T> T load_gl_function(char const *const name) {
  auto const address{glfwGetProcAddress(name)};
  if(!address) throw std::runtime_error{std::string{"the OpenGL driver has no "} + name};
  return reinterpret_cast<T>(address);
}

// Functions common to OpenGL 3.3 core and OpenGL ES 3.0, for the current context.
struct gl_functions {
#define TFX_GL_FUNCTION(name) decltype(&::gl##name) name{load_gl_function<decltype(&::gl##name)>("gl" #name)}
  TFX_GL_FUNCTION(ActiveTexture);
  TFX_GL_FUNCTION(AttachShader);
  TFX_GL_FUNCTION(BindBuffer);
  TFX_GL_FUNCTION(BindFramebuffer);
  TFX_GL_FUNCTION(BindRenderbuffer);
  TFX_GL_FUNCTION(BindTexture);
  TFX_GL_FUNCTION(BindVertexArray);
  TFX_GL_FUNCTION(BlendFunc);
  TFX_GL_FUNCTION(BlitFramebuffer);
  TFX_GL_FUNCTION(BufferData);
  TFX_GL_FUNCTION(CheckFramebufferStatus);
  TFX_GL_FUNCTION(Clear);
  TFX_GL_FUNCTION(ClearBufferuiv);
  TFX_GL_FUNCTION(ClearColor);
  TFX_GL_FUNCTION(ColorMask);
  TFX_GL_FUNCTION(CompileShader);
  TFX_GL_FUNCTION(CreateProgram);
  TFX_GL_FUNCTION(CreateShader);
  TFX_GL_FUNCTION(DeleteBuffers);
  TFX_GL_FUNCTION(DeleteFramebuffers);
  TFX_GL_FUNCTION(DeleteProgram);
  TFX_GL_FUNCTION(DeleteRenderbuffers);
  TFX_GL_FUNCTION(DeleteShader);
  TFX_GL_FUNCTION(DeleteTextures);
  TFX_GL_FUNCTION(DeleteVertexArrays);
  TFX_GL_FUNCTION(DepthFunc);
  TFX_GL_FUNCTION(DepthMask);
  TFX_GL_FUNCTION(Disable);
  TFX_GL_FUNCTION(DrawArrays);
  TFX_GL_FUNCTION(DrawElements);
  TFX_GL_FUNCTION(Enable);
  TFX_GL_FUNCTION(EnableVertexAttribArray);
  TFX_GL_FUNCTION(Finish);
  TFX_GL_FUNCTION(FramebufferRenderbuffer);
  TFX_GL_FUNCTION(FramebufferTexture2D);
  TFX_GL_FUNCTION(GenBuffers);
  TFX_GL_FUNCTION(GenFramebuffers);
  TFX_GL_FUNCTION(GenRenderbuffers);
  TFX_GL_FUNCTION(GenTextures);
  TFX_GL_FUNCTION(GenVertexArrays);
  TFX_GL_FUNCTION(GenerateMipmap);
  TFX_GL_FUNCTION(GetError);
  TFX_GL_FUNCTION(GetIntegerv);
  TFX_GL_FUNCTION(GetProgramInfoLog);
  TFX_GL_FUNCTION(GetProgramiv);
  TFX_GL_FUNCTION(GetShaderInfoLog);
  TFX_GL_FUNCTION(GetShaderiv);
  TFX_GL_FUNCTION(GetUniformLocation);
  TFX_GL_FUNCTION(LinkProgram);
  TFX_GL_FUNCTION(PixelStorei);
  TFX_GL_FUNCTION(ReadPixels);
  TFX_GL_FUNCTION(RenderbufferStorageMultisample);
  TFX_GL_FUNCTION(Scissor);
  TFX_GL_FUNCTION(ShaderSource);
  TFX_GL_FUNCTION(TexImage2D);
  TFX_GL_FUNCTION(TexImage3D);
  TFX_GL_FUNCTION(TexParameteri);
  TFX_GL_FUNCTION(TexSubImage2D);
  TFX_GL_FUNCTION(TexSubImage3D);
  TFX_GL_FUNCTION(Uniform1f);
  TFX_GL_FUNCTION(Uniform1fv);
  TFX_GL_FUNCTION(Uniform1i);
  TFX_GL_FUNCTION(Uniform1ui);
  TFX_GL_FUNCTION(Uniform2f);
  TFX_GL_FUNCTION(Uniform3f);
  TFX_GL_FUNCTION(Uniform3fv);
  TFX_GL_FUNCTION(Uniform4f);
  TFX_GL_FUNCTION(UniformMatrix3fv);
  TFX_GL_FUNCTION(UseProgram);
  TFX_GL_FUNCTION(VertexAttribIPointer);
  TFX_GL_FUNCTION(VertexAttribPointer);
  TFX_GL_FUNCTION(Viewport);
#undef TFX_GL_FUNCTION

  unsigned int compile(GLenum const stage, graphics_api const api, char const *const source, char const *const options = "") const {
    auto const *const header{api == graphics_api::opengl_es
      ? "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp usampler2D;\nprecision highp usampler2DArray;\n"
      : "#version 330 core\n"};
    auto const shader{CreateShader(stage)};
    std::array const sources{header, options, source};
    ShaderSource(shader, static_cast<GLsizei>(sources.size()), sources.data(), nullptr);
    CompileShader(shader);
    GLint compiled{GL_FALSE};
    GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if(compiled == GL_TRUE) return shader;
    std::array<char, 1024> log{};
    GetShaderInfoLog(shader, static_cast<GLsizei>(log.size()), nullptr, log.data());
    throw std::runtime_error{std::string{"cannot compile a display shader: "} + log.data()};
  }
  unsigned int link(graphics_api const api, char const *const vertex_source, char const *const fragment_source, char const *const options = "") const {
    auto const vertex{compile(GL_VERTEX_SHADER, api, vertex_source, options)};
    auto const fragment{compile(GL_FRAGMENT_SHADER, api, fragment_source, options)};
    auto const program{CreateProgram()};
    AttachShader(program, vertex);
    AttachShader(program, fragment);
    LinkProgram(program);
    DeleteShader(vertex);
    DeleteShader(fragment);
    GLint linked{GL_FALSE};
    GetProgramiv(program, GL_LINK_STATUS, &linked);
    if(linked == GL_TRUE) return program;
    std::array<char, 1024> log{};
    GetProgramInfoLog(program, static_cast<GLsizei>(log.size()), nullptr, log.data());
    throw std::runtime_error{std::string{"cannot link a display shader: "} + log.data()};
  }
};

} // namespace tfx::platform
