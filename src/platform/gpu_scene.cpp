#include "gpu_scene.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include "platform/gl_functions.h"
#include "render/horizon.h"

namespace tfx::platform {
namespace {
// Row zero of the target is the top of the picture, as in the software
// framebuffer, so gl_FragCoord and the stipple rules share its coordinates.
char constexpr scene_vertex_source[]{R"(
uniform vec4 lens;
uniform vec3 eye;
uniform sampler2D surface_depth;
uniform bool test_points;
in vec4 position;
in vec3 attributes;
in uvec2 packed_style;
out vec3 surface_attributes;
out float view_depth;
flat out uvec2 surface_style;
void main() {
  vec3 point = position.xyz - eye;
  surface_attributes = attributes;
  surface_style = packed_style;
  view_depth = point.z;
  // Clips at each model's own near distance; the fragment shader writes depth.
  gl_Position = vec4(point.xy * lens.xy + point.z * lens.zw, point.z - 2.0 * position.w, point.z);
  if(test_points) {
    // Show or hide a whole light by its centre. Near the horizon one pixel of
    // ground spans a long distance, so accept the row above or below as well.
    ivec2 size = textureSize(surface_depth, 0);
    vec2 centre = (gl_Position.xy / point.z * 0.5 + 0.5) * vec2(size) - attributes.xy;
    ivec2 pixel = clamp(ivec2(centre), ivec2(0, 1), size - ivec2(1, 2));
    float farthest = max(texelFetch(surface_depth, pixel, 0).r, max(texelFetch(surface_depth, pixel - ivec2(0, 1), 0).r, texelFetch(surface_depth, pixel + ivec2(0, 1), 0).r));
    if(log2(1.0 + point.z) / 24.0 > farthest) gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
  }
}
)"};
char constexpr scene_fragment_source[]{R"(
uniform usampler2DArray pages;
uniform usampler2D remaps;
uniform usampler2DArray overlays;
uniform int overlay_scale;
uniform float far_distance;
uniform uint noise_seed;
in vec3 surface_attributes;
in float view_depth;
flat in uvec2 surface_style;
out uint index;

bool stippled_out(ivec2 pixel, int mode) {
  if(mode == 0) return ((pixel.x + pixel.y) & 1) == 0;
  if(mode == 1) return (pixel.x & 3) != ((pixel.y & 1) != 0 ? 3 : 1);
  if(mode == 2) return (pixel.y & 1) != 0 || (pixel.x & 7) != ((pixel.y >> 1) & 1) * 4 + 3;
  if(mode == 3) return pixel.y % 3 != 0 || (pixel.x & 15) != ((pixel.y / 3) & 1) * 8 + 3;
  if(mode == 4) {
    if(((pixel.x + pixel.y) & 1) != 0) return true;
    uint hash = (uint(pixel.x) * 73856093u) ^ (uint(pixel.y) * 19349663u) ^ (noise_seed * 83492791u);
    hash = (hash ^ (hash >> 13)) * 1274126177u;
    return ((hash >> 16) & 1u) != 0u;
  }
  if(mode == 7) return (pixel.y & 1) != 0;
  return false;
}

void main() {
  if(view_depth > far_distance) discard;
  uint colour = surface_style.x & 255u;
  int mode = int((surface_style.x >> 8) & 15u) - 1;
  uint kind = (surface_style.x >> 12) & 15u;
  int remap = int((surface_style.x >> 16) & 255u);
  if(stippled_out(ivec2(gl_FragCoord.xy), mode)) discard;
  if(kind == 1u) {
    colour = uint(clamp(floor(surface_attributes.z + 0.002), 0.0, 255.0));
    if(remap != 255) colour = texelFetch(remaps, ivec2(int(colour), remap), 0).r;
  } else if(kind == 2u) {
    int overlay = int(surface_style.y >> 16);
    ivec2 texel = clamp(ivec2(surface_attributes.xy), ivec2(0), ivec2(255, 191));
    colour = texelFetch(pages, ivec3(texel, int(surface_style.y & 65535u)), 0).r;
    uint replacement = 0u;
    if(overlay != 0) {
      ivec2 fine = clamp(ivec2(surface_attributes.xy * float(overlay_scale)), ivec2(0), ivec2(256, 192) * overlay_scale - 1);
      replacement = texelFetch(overlays, ivec3(fine, overlay - 1), 0).r;
    }
    if(replacement != 0u) {
      colour = replacement & 255u;
    } else {
      if(colour == 0u) discard;
      if(remap != 255) colour = texelFetch(remaps, ivec2(int(colour), remap), 0).r;
      if(colour == 0u) discard;
    }
  } else if(kind == 3u) {
    if(dot(surface_attributes.xy, surface_attributes.xy) > surface_attributes.z + 0.01) discard;
  }
  index = colour;
  // Even relative precision from the cockpit to the edge of the map.
  gl_FragDepth = log2(1.0 + view_depth) / 24.0;
}
)"};
char constexpr horizon_vertex_source[]{R"(
void main() {
  gl_Position = vec4(float(gl_VertexID & 1) * 4.0 - 1.0, float(gl_VertexID >> 1) * 4.0 - 1.0, 0.0, 1.0);
}
)"};
char constexpr horizon_fragment_source[]{R"(
uniform vec3 right;
uniform vec3 down;
uniform vec3 forward;
uniform vec3 heading;
uniform vec3 projection;
uniform float height;
uniform float ground_phase;
uniform float sky_slopes[10];
out uint index;
void main() {
  vec2 offset = (gl_FragCoord.xy - projection.xy) / projection.z;
  vec3 ray = forward + right * offset.x + down * offset.y;
  if(ray.y > 0.0) {
    float band = min(16.0, (height * length(ray.xz) / ray.y + ground_phase) / 1375.0);
    index = 224u + uint(clamp(int(band), 0, 15));
    return;
  }
  index = 240u;
  float depth = dot(ray, heading);
  for(int i = 0; i < 10; ++i) if(-ray.y >= sky_slopes[i] * depth) index += 1u;
}
)"};
} // anonymous namespace

gpu_scene::gpu_scene(graphics_api const api)
  : gl{std::make_unique<gl_functions const>()} {
  scene_program = gl->link(api, scene_vertex_source, scene_fragment_source);
  horizon_program = gl->link(api, horizon_vertex_source, horizon_fragment_source);
  gl->GenVertexArrays(1, &vertex_array);
  gl->GenVertexArrays(1, &empty_array);
  gl->GenBuffers(1, &vertex_buffer);
  gl->GenBuffers(1, &index_buffer);
  gl->BindVertexArray(vertex_array);
  gl->BindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
  gl->BindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
  auto const attribute{[&](char const *const name, int const count, size_t const offset, bool const integer){
    auto const location{gl->GetAttribLocation(scene_program, name)};
    if(location < 0) throw std::runtime_error{std::string{"scene shader has no input "} + name};
    auto const *const address{reinterpret_cast<void const *>(offset)};
    auto const index{static_cast<GLuint>(location)};
    if(integer) gl->VertexAttribIPointer(index, count, GL_UNSIGNED_INT, sizeof(render::draw_vertex), address);
    else gl->VertexAttribPointer(index, count, GL_FLOAT, GL_FALSE, sizeof(render::draw_vertex), address);
    gl->EnableVertexAttribArray(index);
  }};
  attribute("position", 4, offsetof(render::draw_vertex, position), false);
  attribute("attributes", 3, offsetof(render::draw_vertex, uv), false);
  attribute("packed_style", 2, offsetof(render::draw_vertex, style), true);
  gl->BindVertexArray(0);
  auto const texture{[&](unsigned int &name, GLenum const target){
    gl->GenTextures(1, &name);
    gl->BindTexture(target, name);
    for(auto const parameter : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) gl->TexParameteri(target, static_cast<GLenum>(parameter), GL_NEAREST);
    for(auto const parameter : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) gl->TexParameteri(target, static_cast<GLenum>(parameter), GL_CLAMP_TO_EDGE);
  }};
  texture(image, GL_TEXTURE_2D);
  texture(depth, GL_TEXTURE_2D);
  texture(remap_texture, GL_TEXTURE_2D);
  texture(page_texture, GL_TEXTURE_2D_ARRAY);
  texture(overlay_texture, GL_TEXTURE_2D_ARRAY);
  gl->GenFramebuffers(1, &framebuffer);
  gl->UseProgram(scene_program);
  gl->Uniform1i(gl->GetUniformLocation(scene_program, "pages"), 0);
  gl->Uniform1i(gl->GetUniformLocation(scene_program, "remaps"), 1);
  gl->Uniform1i(gl->GetUniformLocation(scene_program, "overlays"), 2);
  gl->Uniform1i(gl->GetUniformLocation(scene_program, "surface_depth"), 3);
  gl->Uniform1i(gl->GetUniformLocation(scene_program, "overlay_scale"), render::draw_list::overlay_scale);
  if(gl->GetError() != GL_NO_ERROR) throw std::runtime_error{"cannot prepare the hardware scene renderer"};
}

gpu_scene::~gpu_scene() {
  gl->DeleteFramebuffers(1, &framebuffer);
  for(auto const &name : {image, depth, page_texture, remap_texture, overlay_texture}) gl->DeleteTextures(1, &name);
  for(auto const &name : {vertex_buffer, index_buffer}) gl->DeleteBuffers(1, &name);
  for(auto const &name : {vertex_array, empty_array}) gl->DeleteVertexArrays(1, &name);
  gl->DeleteProgram(scene_program);
  gl->DeleteProgram(horizon_program);
}

void gpu_scene::resize(vec2<int> const &dimensions) {
  if(size == dimensions) return;
  gl->BindTexture(GL_TEXTURE_2D, image);
  gl->TexImage2D(GL_TEXTURE_2D, 0, GL_R8UI, dimensions.x, dimensions.y, 0, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
  gl->BindTexture(GL_TEXTURE_2D, depth);
  gl->TexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32F, dimensions.x, dimensions.y, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
  gl->BindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  gl->FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, image, 0);
  gl->FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
  bool const complete{gl->CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE};
  gl->BindFramebuffer(GL_FRAMEBUFFER, 0);
  if(!complete || gl->GetError() != GL_NO_ERROR) throw std::runtime_error{"cannot allocate the hardware scene image"};
  size = vec2<int>{dimensions};
}

void gpu_scene::upload(render::draw_list const &list) {
  auto const bytes{[](auto const &data){return static_cast<GLsizeiptr>(data.size() * sizeof(data.front()));}};
  gl->BindVertexArray(vertex_array);
  gl->BindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
  gl->BufferData(GL_ARRAY_BUFFER, bytes(list.vertices), list.vertices.data(), GL_STREAM_DRAW);
  std::vector<uint32_t> indices;
  indices.reserve(list.occluders.size() + list.triangles.size() + list.points.size());
  for(auto const *part : {&list.occluders, &list.triangles, &list.points}) indices.insert(indices.end(), part->begin(), part->end());
  gl->BufferData(GL_ELEMENT_ARRAY_BUFFER, bytes(indices), indices.data(), GL_STREAM_DRAW);
  gl->BindVertexArray(0);
  gl->PixelStorei(GL_UNPACK_ALIGNMENT, 1);
  auto const page{render::draw_list::page_size};
  // Page artwork never changes while it is loaded; only a new set needs uploading.
  bool const same_pages{std::ranges::equal(uploaded_pages, list.pages, [](auto const &a, auto const &b){return a.data() == b.data() && a.size() == b.size();})};
  if(!same_pages && !list.pages.empty()) {
    gl->BindTexture(GL_TEXTURE_2D_ARRAY, page_texture);
    gl->TexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R8UI, page.x, page.y, static_cast<GLsizei>(list.pages.size()), 0, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
    for(size_t i{0}; i != list.pages.size(); ++i) {
      if(list.pages[i].size() < static_cast<size_t>(page.x * page.y)) throw std::runtime_error{"texture page is too small for the hardware renderer"};
      gl->TexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, static_cast<GLint>(i), page.x, page.y, 1, GL_RED_INTEGER, GL_UNSIGNED_BYTE, list.pages[i].data());
    }
    uploaded_pages = list.pages;
  }
  if(!list.remaps.empty()) {
    std::vector<uint8_t> rows;
    for(auto const *map : list.remaps) rows.insert(rows.end(), map->begin(), map->end());
    gl->BindTexture(GL_TEXTURE_2D, remap_texture);
    gl->TexImage2D(GL_TEXTURE_2D, 0, GL_R8UI, 256, static_cast<GLsizei>(list.remaps.size()), 0, GL_RED_INTEGER, GL_UNSIGNED_BYTE, rows.data());
  }
  if(!list.overlays.empty()) {
    vec2<int> const fine{page * render::draw_list::overlay_scale};
    gl->BindTexture(GL_TEXTURE_2D_ARRAY, overlay_texture);
    gl->TexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R16UI, fine.x, fine.y, static_cast<GLsizei>(list.overlays.size()), 0, GL_RED_INTEGER, GL_UNSIGNED_SHORT, nullptr);
    for(size_t i{0}; i != list.overlays.size(); ++i) {
      gl->TexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, static_cast<GLint>(i), fine.x, fine.y, 1, GL_RED_INTEGER, GL_UNSIGNED_SHORT, list.overlays[i].data());
    }
  }
  gl->PixelStorei(GL_UNPACK_ALIGNMENT, 4);
  ++noise_seed;
}

void gpu_scene::draw(render::draw_list const &list, render::camera const &view, int16_t const ground_phase, vec2<int> const &dimensions, vec3f const &eye) {
  resize(dimensions);
  auto const real{[](double const value){return static_cast<float>(value);}};
  gl->BindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  gl->Viewport(0, 0, size.x, size.y);
  gl->Disable(GL_DEPTH_TEST);
  // The software painter leaves pixels beyond the authored viewport black.
  int const width{std::min(size.x, view.viewport_maximum.x + 1)};
  int const height{std::min(size.y, view.viewport_maximum.y + 1)};
  if(width < size.x || height < size.y) {
    std::array<GLuint, 4> constexpr black{};
    gl->ClearBufferuiv(GL_COLOR, 0, black.data());
  }
  gl->Enable(GL_SCISSOR_TEST);
  gl->Scissor(0, 0, width, height);
  gl->UseProgram(horizon_program);
  auto const uniform{[&](unsigned int const program, char const *const name){return gl->GetUniformLocation(program, name);}};
  auto const direction{[&](char const *const name, vec3d const &value){gl->Uniform3f(uniform(horizon_program, name), real(value.x), real(value.y), real(value.z));}};
  auto const horizon{render::measure_horizon(view)};
  direction("right", view.right);
  direction("down", view.down);
  direction("forward", view.forward);
  direction("heading", horizon.heading);
  direction("projection", {view.projection_origin.x, view.projection_origin.y, view.focal_distance});
  gl->Uniform1f(uniform(horizon_program, "height"), real(horizon.height));
  gl->Uniform1f(uniform(horizon_program, "ground_phase"), ground_phase);
  std::array<float, 10> slopes;
  std::ranges::transform(horizon.sky_slopes, slopes.begin(), real);
  gl->Uniform1fv(uniform(horizon_program, "sky_slopes"), static_cast<GLsizei>(slopes.size()), slopes.data());
  gl->BindVertexArray(empty_array);
  gl->DrawArrays(GL_TRIANGLES, 0, 3);

  gl->UseProgram(scene_program);
  gl->Uniform4f(uniform(scene_program, "lens"), real(2 * view.focal_distance / size.x), real(2 * view.focal_distance / size.y), real(2 * view.projection_origin.x / size.x - 1), real(2 * view.projection_origin.y / size.y - 1));
  gl->Uniform3f(uniform(scene_program, "eye"), eye.x, eye.y, eye.z);
  gl->Uniform1f(uniform(scene_program, "far_distance"), std::isfinite(view.far_distance) ? real(view.far_distance) : 1e30f);
  gl->Uniform1ui(uniform(scene_program, "noise_seed"), noise_seed);
  gl->Uniform1i(uniform(scene_program, "test_points"), 0);
  gl->ActiveTexture(GL_TEXTURE3);
  gl->BindTexture(GL_TEXTURE_2D, 0);
  gl->ActiveTexture(GL_TEXTURE2);
  gl->BindTexture(GL_TEXTURE_2D_ARRAY, overlay_texture);
  gl->ActiveTexture(GL_TEXTURE1);
  gl->BindTexture(GL_TEXTURE_2D, remap_texture);
  gl->ActiveTexture(GL_TEXTURE0);
  gl->BindTexture(GL_TEXTURE_2D_ARRAY, page_texture);
  gl->BindVertexArray(vertex_array);
  auto const elements{[&](size_t const first, size_t const count){
    if(count) gl->DrawElements(GL_TRIANGLES, static_cast<GLsizei>(count), GL_UNSIGNED_INT, reinterpret_cast<void const *>(first * sizeof(uint32_t)));
  }};
  if(!list.points.empty()) {
    // Points need the nearest surface, which painter's order does not provide.
    gl->ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    gl->DepthMask(GL_TRUE);
    gl->Clear(GL_DEPTH_BUFFER_BIT);
    gl->Enable(GL_DEPTH_TEST);
    gl->DepthFunc(GL_LESS);
    elements(0, list.occluders.size());
    gl->ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl->Disable(GL_DEPTH_TEST);
  }
  elements(list.occluders.size(), list.triangles.size());
  if(!list.points.empty()) {
    // Sampling an attached depth image is undefined, so detach it first.
    gl->FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
    gl->ActiveTexture(GL_TEXTURE3);
    gl->BindTexture(GL_TEXTURE_2D, depth);
    gl->ActiveTexture(GL_TEXTURE0);
    gl->Uniform1i(uniform(scene_program, "test_points"), 1);
    elements(list.occluders.size() + list.triangles.size(), list.points.size());
    gl->FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
  }
  gl->Disable(GL_SCISSOR_TEST);
  gl->BindVertexArray(0);
  gl->BindFramebuffer(GL_FRAMEBUFFER, 0);
  if(auto const error{gl->GetError()}; error != GL_NO_ERROR) throw std::runtime_error{"hardware scene drawing failed with OpenGL error " + std::to_string(error)};
}

void gpu_scene::read(render::framebuffer &target) const {
  if(target.size != size) target.resize(size);
  gl->BindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  gl->PixelStorei(GL_PACK_ALIGNMENT, 1);
  gl->ReadPixels(0, 0, size.x, size.y, GL_RED_INTEGER, GL_UNSIGNED_BYTE, target.pixels.data());
  gl->PixelStorei(GL_PACK_ALIGNMENT, 4);
  gl->BindFramebuffer(GL_FRAMEBUFFER, 0);
  // ES 3.0 lets a driver refuse single-channel reads.
  if(gl->GetError() != GL_NO_ERROR) throw std::runtime_error{"this OpenGL driver cannot read back the hardware scene"};
}

void gpu_scene::finish() const {
  gl->Finish();
}

} // namespace tfx::platform
