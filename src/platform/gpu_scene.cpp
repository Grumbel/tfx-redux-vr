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
uniform mat3 orientation;
uniform vec2 point_scale;
uniform sampler2D surface_depth;
uniform bool test_points;
layout(location = 0) in vec4 position;
layout(location = 1) in vec3 attributes;
layout(location = 2) in uvec2 packed_style;
out vec3 surface_attributes;
out float view_depth;
flat out uvec2 surface_style;
void main() {
  vec3 point = orientation * (position.xyz - eye);
  surface_attributes = attributes;
  surface_style = packed_style;
  view_depth = point.z;
  // Clips at each model's own near distance; the fragment shader writes depth.
  gl_Position = vec4(point.xy * lens.xy + point.z * lens.zw, point.z - 2.0 * position.w, point.z);
  if(test_points) {
    // Show or hide a whole light by its centre. Near the horizon one pixel of
    // ground spans a long distance, so accept the row above or below as well.
    ivec2 size = textureSize(surface_depth, 0);
    vec2 centre = (gl_Position.xy / point.z * 0.5 + 0.5) * vec2(size) - attributes.xy * point_scale;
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
#ifdef DIRECT_COLOUR
uniform sampler2D palette;
out vec4 light;
// The share of pixels that each stipple pattern keeps.
float opacity(int mode) {
  if(mode == 0 || mode == 7) return 0.5;
  if(mode == 1 || mode == 4) return 0.25;
  if(mode == 2) return 0.0625;
  if(mode == 3) return 0.0208;
  return 1.0;
}
#else
out uint index;
#endif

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
#ifndef DIRECT_COLOUR
  if(stippled_out(ivec2(gl_FragCoord.xy), mode)) discard;
#endif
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
#ifdef DIRECT_COLOUR
  light = vec4(texelFetch(palette, ivec2(int(colour), 0), 0).rgb, opacity(mode));
#else
  index = colour;
  // Even relative precision from the cockpit to the edge of the map.
  gl_FragDepth = log2(1.0 + view_depth) / 24.0;
#endif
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
uniform vec4 projection;
uniform float height;
uniform float ground_phase;
uniform float sky_slopes[10];
#ifdef DIRECT_COLOUR
uniform sampler2D palette;
out vec4 light;
#else
out uint index;
#endif
void show(uint colour) {
#ifdef DIRECT_COLOUR
  light = vec4(texelFetch(palette, ivec2(int(colour), 0), 0).rgb, 1.0);
#else
  index = colour;
#endif
}
void main() {
  vec2 offset = (gl_FragCoord.xy - projection.xy) / projection.zw;
  vec3 ray = forward + right * offset.x + down * offset.y;
  if(ray.y > 0.0) {
    float band = min(16.0, (height * length(ray.xz) / ray.y + ground_phase) / 1375.0);
    show(224u + uint(clamp(int(band), 0, 15)));
    return;
  }
  uint colour = 240u;
#ifdef DIRECT_COLOUR
  // Level bands all around, so that turning the head leaves the sky in place.
  float depth = length(ray.xz);
#else
  float depth = dot(ray, heading);
#endif
  for(int i = 0; i < 10; ++i) if(-ray.y >= sky_slopes[i] * depth) colour += 1u;
  show(colour);
}
)"};
char constexpr layer_fragment_source[]{R"(
uniform vec4 projection;
uniform mat3 orientation;
uniform mat3 axes;
uniform vec3 placement;
uniform vec3 edges[6];
uniform bool on_glass;
uniform bool show_interface;
uniform bool show_symbols;
uniform usampler2D interface_pixels;
uniform sampler2D symbols;
uniform sampler2D palette;
out vec4 light;
void main() {
  vec3 ray = orientation * vec3((gl_FragCoord.xy - projection.xy) / projection.zw, 1.0);
  vec3 direction = axes * ray;
  // Taken before leaving any pixel out, as the derivatives need all of them.
  float depth = max(direction.z, 1e-3);
  vec2 point = placement.xy + direction.xy / depth * placement.z;
  float glow = texture(symbols, point / vec2(320.0, 200.0)).r;
  if(direction.z <= 1e-3 || any(lessThan(point, vec2(0.0))) || any(greaterThanEqual(point, vec2(320.0, 200.0)))) discard;
  if(on_glass) for(int i = 0; i < 6; ++i) if(dot(edges[i], ray) < 0.0) discard;
  light = vec4(0.0);
  if(show_symbols) light.rgb = texelFetch(palette, ivec2(6, 0), 0).rgb * glow * 0.9;
  if(show_interface) {
    uvec2 pixel = texelFetch(interface_pixels, ivec2(point), 0).rg;
    if(pixel.g != 0u) light = vec4(texelFetch(palette, ivec2(int(pixel.r), 0), 0).rgb, 1.0);
  }
}
)"};
float real(double const value) {
  return static_cast<float>(value);
}
std::array<float, 9> columns(mat3d const &matrix) {
  std::array<float, 9> result;
  std::ranges::transform(matrix.data, result.begin(), real);
  return result;
}
} // anonymous namespace

// Where the view axis meets the target, and its scale, in pixels.
struct gpu_scene::lens {
  vec2d origin;
  vec2d focal_distance;
  vec2<int> size;
  vec2d point_scale{1, 1};
};

gpu_scene::gpu_scene(graphics_api const requested_api)
  : gl{std::make_unique<gl_functions const>()},
    api{requested_api} {
  scene_program = gl->link(api, scene_vertex_source, scene_fragment_source);
  horizon_program = gl->link(api, horizon_vertex_source, horizon_fragment_source);
  gl->GenVertexArrays(1, &vertex_array);
  gl->GenVertexArrays(1, &empty_array);
  gl->GenBuffers(1, &vertex_buffer);
  gl->GenBuffers(1, &index_buffer);
  gl->BindVertexArray(vertex_array);
  gl->BindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
  gl->BindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
  auto const attribute{[&](GLuint const index, int const count, size_t const offset, bool const integer){
    auto const *const address{reinterpret_cast<void const *>(offset)};
    if(integer) gl->VertexAttribIPointer(index, count, GL_UNSIGNED_INT, sizeof(render::draw_vertex), address);
    else gl->VertexAttribPointer(index, count, GL_FLOAT, GL_FALSE, sizeof(render::draw_vertex), address);
    gl->EnableVertexAttribArray(index);
  }};
  attribute(0, 4, offsetof(render::draw_vertex, position), false);
  attribute(1, 3, offsetof(render::draw_vertex, uv), false);
  attribute(2, 2, offsetof(render::draw_vertex, style), true);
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
  for(auto const &name : {colour.smooth_framebuffer, colour.plain_framebuffer}) gl->DeleteFramebuffers(1, &name);
  for(auto const &name : {colour.palette, colour.interface, colour.symbols}) gl->DeleteTextures(1, &name);
  gl->DeleteRenderbuffers(1, &colour.samples);
  for(auto const name : {colour.scene_program, colour.horizon_program, colour.layer_program}) gl->DeleteProgram(name);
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

void gpu_scene::elements(size_t const first, size_t const count) const {
  if(count) gl->DrawElements(GL_TRIANGLES, static_cast<GLsizei>(count), GL_UNSIGNED_INT, reinterpret_cast<void const *>(first * sizeof(uint32_t)));
}

void gpu_scene::draw_horizon(unsigned int const program, lens const &optics, render::camera const &view, mat3d const &rotation, int16_t const ground_phase) {
  gl->UseProgram(program);
  auto const uniform{[&](char const *const name){return gl->GetUniformLocation(program, name);}};
  auto const direction{[&](char const *const name, vec3d const &value){gl->Uniform3f(uniform(name), real(value.x), real(value.y), real(value.z));}};
  auto const world{[&](vec3d const &axis){
    auto const local{rotation * axis};
    return view.right * local.x + view.down * local.y + view.forward * local.z;
  }};
  auto const horizon{render::measure_horizon(view)};
  direction("right", world({1, 0, 0}));
  direction("down", world({0, 1, 0}));
  direction("forward", world({0, 0, 1}));
  direction("heading", horizon.heading);
  gl->Uniform4f(uniform("projection"), real(optics.origin.x), real(optics.origin.y), real(optics.focal_distance.x), real(optics.focal_distance.y));
  gl->Uniform1f(uniform("height"), real(horizon.height));
  gl->Uniform1f(uniform("ground_phase"), ground_phase);
  std::array<float, 10> slopes;
  std::ranges::transform(horizon.sky_slopes, slopes.begin(), real);
  gl->Uniform1fv(uniform("sky_slopes"), static_cast<GLsizei>(slopes.size()), slopes.data());
  gl->BindVertexArray(empty_array);
  gl->DrawArrays(GL_TRIANGLES, 0, 3);
}

void gpu_scene::bind_scene(unsigned int const program, lens const &optics, mat3d const &rotation, vec3d const &position, double const far_distance) {
  gl->UseProgram(program);
  auto const uniform{[&](char const *const name){return gl->GetUniformLocation(program, name);}};
  gl->Uniform4f(uniform("lens"), real(2 * optics.focal_distance.x / optics.size.x), real(2 * optics.focal_distance.y / optics.size.y), real(2 * optics.origin.x / optics.size.x - 1), real(2 * optics.origin.y / optics.size.y - 1));
  gl->Uniform3f(uniform("eye"), real(position.x), real(position.y), real(position.z));
  auto const orientation{columns(rotation.transpose())};
  gl->UniformMatrix3fv(uniform("orientation"), 1, GL_FALSE, orientation.data());
  gl->Uniform2f(uniform("point_scale"), real(optics.point_scale.x), real(optics.point_scale.y));
  gl->Uniform1f(uniform("far_distance"), std::isfinite(far_distance) ? real(far_distance) : 1e30f);
  gl->Uniform1ui(uniform("noise_seed"), noise_seed);
  gl->Uniform1i(uniform("test_points"), 0);
  gl->ActiveTexture(GL_TEXTURE3);
  gl->BindTexture(GL_TEXTURE_2D, 0);
  gl->ActiveTexture(GL_TEXTURE2);
  gl->BindTexture(GL_TEXTURE_2D_ARRAY, overlay_texture);
  gl->ActiveTexture(GL_TEXTURE1);
  gl->BindTexture(GL_TEXTURE_2D, remap_texture);
  gl->ActiveTexture(GL_TEXTURE0);
  gl->BindTexture(GL_TEXTURE_2D_ARRAY, page_texture);
  gl->BindVertexArray(vertex_array);
}

void gpu_scene::draw(render::draw_list const &list, render::camera const &view, int16_t const ground_phase, vec2<int> const &dimensions, vec3f const &eye) {
  resize(dimensions);
  lens const optics{
    .origin{vec2d{view.projection_origin}},
    .focal_distance{view.focal_distance, view.focal_distance},
    .size{vec2<int>{dimensions}},
  };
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
  draw_horizon(horizon_program, optics, view, {}, ground_phase);
  bind_scene(scene_program, optics, {}, vec3d{eye}, view.far_distance);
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
    gl->Uniform1i(gl->GetUniformLocation(scene_program, "test_points"), 1);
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

void gpu_scene::prepare_colour() {
  if(colour.scene_program) return;
  char const *const options{"#define DIRECT_COLOUR\n"};
  colour.horizon_program = gl->link(api, horizon_vertex_source, horizon_fragment_source, options);
  colour.layer_program = gl->link(api, horizon_vertex_source, layer_fragment_source, options);
  colour.scene_program = gl->link(api, scene_vertex_source, scene_fragment_source, options);
  // Units 0 to 3 are the same as for the indexed renderer.
  auto const samplers{[&](unsigned int const program, std::initializer_list<std::pair<char const *, int>> const names){
    gl->UseProgram(program);
    for(auto const &[name, unit] : names) gl->Uniform1i(gl->GetUniformLocation(program, name), unit);
  }};
  samplers(colour.scene_program, {{"pages", 0}, {"remaps", 1}, {"overlays", 2}, {"surface_depth", 3}, {"palette", 4}, {"overlay_scale", render::draw_list::overlay_scale}});
  samplers(colour.horizon_program, {{"palette", 4}});
  samplers(colour.layer_program, {{"palette", 4}, {"interface_pixels", 5}, {"symbols", 6}});
  for(auto *const name : {&colour.palette, &colour.interface, &colour.symbols}) {
    gl->GenTextures(1, name);
    gl->BindTexture(GL_TEXTURE_2D, *name);
    bool const smooth{name == &colour.symbols};
    gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST);
    gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  }
  gl->GenRenderbuffers(1, &colour.samples);
  gl->GenFramebuffers(1, &colour.smooth_framebuffer);
  gl->GenFramebuffers(1, &colour.plain_framebuffer);
  if(gl->GetError() != GL_NO_ERROR) throw std::runtime_error{"cannot prepare the headset renderer"};
}

void gpu_scene::upload_colours(render::palette const &colours) {
  prepare_colour();
  std::array<render::rgba_pixel, 256> pixels;
  std::ranges::transform(colours, pixels.begin(), [](auto const &source){return render::rgba_pixel{source.r, source.g, source.b, 255};});
  gl->ActiveTexture(GL_TEXTURE0);
  gl->BindTexture(GL_TEXTURE_2D, colour.palette);
  gl->TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 256, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
}

void gpu_scene::upload_interface(render::framebuffer const &interface, std::span<uint8_t const> const symbols, vec2<int> const &symbol_size) {
  if(interface.coverage.size() != interface.pixels.size() || symbols.size() != render::framebuffer::pixel_count(symbol_size)) throw std::logic_error{"interface layers are incomplete"};
  prepare_colour();
  std::vector<uint8_t> pairs;
  pairs.reserve(interface.pixels.size() * 2);
  for(size_t i{0}; i != interface.pixels.size(); ++i) {
    pairs.push_back(interface.pixels[i]);
    pairs.push_back(interface.coverage[i]);
  }
  gl->ActiveTexture(GL_TEXTURE0);
  gl->PixelStorei(GL_UNPACK_ALIGNMENT, 1);
  gl->BindTexture(GL_TEXTURE_2D, colour.interface);
  gl->TexImage2D(GL_TEXTURE_2D, 0, GL_RG8UI, interface.size.x, interface.size.y, 0, GL_RG_INTEGER, GL_UNSIGNED_BYTE, pairs.data());
  gl->BindTexture(GL_TEXTURE_2D, colour.symbols);
  if(colour.symbol_size == symbol_size) gl->TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, symbol_size.x, symbol_size.y, GL_RED, GL_UNSIGNED_BYTE, symbols.data());
  else gl->TexImage2D(GL_TEXTURE_2D, 0, GL_R8, symbol_size.x, symbol_size.y, 0, GL_RED, GL_UNSIGNED_BYTE, symbols.data());
  colour.symbol_size = vec2<int>{symbol_size};
  gl->GenerateMipmap(GL_TEXTURE_2D);
  gl->PixelStorei(GL_UNPACK_ALIGNMENT, 4);
}

void gpu_scene::draw_eye(render::draw_list const &list, render::camera const &view, eye_view const &eye, int16_t const ground_phase, std::span<optical_layer const> const layers, unsigned int const texture, vec2<int> const &dimensions) {
  prepare_colour();
  resize(dimensions);
  if(colour.size != dimensions) {
    int constexpr wanted_samples{4};
    GLint limit{0};
    gl->GetIntegerv(GL_MAX_SAMPLES, &limit);
    gl->BindRenderbuffer(GL_RENDERBUFFER, colour.samples);
    gl->RenderbufferStorageMultisample(GL_RENDERBUFFER, std::min(wanted_samples, limit), GL_SRGB8_ALPHA8, dimensions.x, dimensions.y);
    gl->BindFramebuffer(GL_FRAMEBUFFER, colour.smooth_framebuffer);
    gl->FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, colour.samples);
    if(gl->CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) throw std::runtime_error{"cannot allocate the headset image"};
    colour.size = vec2<int>{dimensions};
  }
  auto const extent{eye.high - eye.low};
  // The bottom row comes first, so the vertical scale is negative.
  vec2d const focal{size.x / extent.x, -size.y / extent.y};
  lens const optics{
    .origin{-eye.low.x * focal.x, -eye.high.y * focal.y},
    .focal_distance{vec2d{focal}},
    .size{vec2<int>{size}},
    .point_scale{focal / view.focal_distance},
  };
  gl->Viewport(0, 0, size.x, size.y);
  gl->Disable(GL_SCISSOR_TEST);
  gl->Disable(GL_DEPTH_TEST);
  if(!list.points.empty()) {
    gl->BindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    bind_scene(scene_program, optics, eye.rotation, eye.position, view.far_distance);
    gl->ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    gl->DepthMask(GL_TRUE);
    gl->Clear(GL_DEPTH_BUFFER_BIT);
    gl->Enable(GL_DEPTH_TEST);
    gl->DepthFunc(GL_LESS);
    elements(0, list.occluders.size());
    gl->ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl->Disable(GL_DEPTH_TEST);
  }
  // Colours are already encoded for display; sRGB conversion stays disabled.
  gl->BindFramebuffer(GL_FRAMEBUFFER, colour.smooth_framebuffer);
  gl->ActiveTexture(GL_TEXTURE4);
  gl->BindTexture(GL_TEXTURE_2D, colour.palette);
  draw_horizon(colour.horizon_program, optics, view, eye.rotation, ground_phase);
  gl->Enable(GL_BLEND);
  gl->BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  bind_scene(colour.scene_program, optics, eye.rotation, eye.position, view.far_distance);
  elements(list.occluders.size(), list.triangles.size());
  if(!list.points.empty()) {
    gl->ActiveTexture(GL_TEXTURE3);
    gl->BindTexture(GL_TEXTURE_2D, depth);
    gl->Uniform1i(gl->GetUniformLocation(colour.scene_program, "test_points"), 1);
    elements(list.occluders.size() + list.triangles.size(), list.points.size());
  }
  gl->BlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  gl->UseProgram(colour.layer_program);
  gl->BindVertexArray(empty_array);
  gl->ActiveTexture(GL_TEXTURE5);
  gl->BindTexture(GL_TEXTURE_2D, colour.interface);
  gl->ActiveTexture(GL_TEXTURE6);
  gl->BindTexture(GL_TEXTURE_2D, colour.symbols);
  auto const uniform{[&](char const *const name){return gl->GetUniformLocation(colour.layer_program, name);}};
  auto const orientation{columns(eye.rotation)};
  gl->Uniform4f(uniform("projection"), real(optics.origin.x), real(optics.origin.y), real(focal.x), real(focal.y));
  gl->UniformMatrix3fv(uniform("orientation"), 1, GL_FALSE, orientation.data());
  for(auto const &layer : layers) {
    auto const axes{columns(layer.axes)};
    gl->UniformMatrix3fv(uniform("axes"), 1, GL_FALSE, axes.data());
    gl->Uniform3f(uniform("placement"), real(layer.origin.x), real(layer.origin.y), real(layer.focal_distance));
    gl->Uniform1i(uniform("show_interface"), layer.interface);
    gl->Uniform1i(uniform("show_symbols"), layer.symbols);
    gl->Uniform1i(uniform("on_glass"), layer.glass.has_value());
    if(layer.glass) {
      auto corners{*layer.glass};
      vec3d centre{0, 0, 0};
      for(auto &corner : corners) {
        corner -= eye.position;
        centre += corner;
      }
      std::array<float, 18> edges;
      for(size_t i{0}; i != corners.size(); ++i) {
        auto edge{corners[i].cross(corners[(i + 1) % corners.size()])};
        if(edge.dot(centre) < 0) edge = -edge;
        for(unsigned int axis{0}; axis != 3; ++axis) edges[i * 3 + axis] = real(edge[axis]);
      }
      gl->Uniform3fv(uniform("edges"), static_cast<GLsizei>(corners.size()), edges.data());
    }
    gl->DrawArrays(GL_TRIANGLES, 0, 3);
  }
  gl->Disable(GL_BLEND);
  gl->BindVertexArray(0);
  gl->ActiveTexture(GL_TEXTURE0);
  gl->BindFramebuffer(GL_DRAW_FRAMEBUFFER, colour.plain_framebuffer);
  gl->FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
  if(gl->CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) throw std::runtime_error{"the headset's images do not work with this OpenGL driver"};
  gl->BindFramebuffer(GL_READ_FRAMEBUFFER, colour.smooth_framebuffer);
  gl->BlitFramebuffer(0, 0, size.x, size.y, 0, 0, size.x, size.y, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  gl->BindFramebuffer(GL_FRAMEBUFFER, 0);
  if(auto const error{gl->GetError()}; error != GL_NO_ERROR) throw std::runtime_error{"headset drawing failed with OpenGL error " + std::to_string(error)};
}

void gpu_scene::mirror(vec2<int> const &window_size) const {
  if(window_size.x <= 0 || window_size.y <= 0) return;
  double const scale{std::min(colour.size.x / static_cast<double>(window_size.x), colour.size.y / static_cast<double>(window_size.y))};
  vec2<int> const area{static_cast<int>(window_size.x * scale), static_cast<int>(window_size.y * scale)};
  vec2<int> const from{(colour.size - area) / 2};
  gl->BindFramebuffer(GL_READ_FRAMEBUFFER, colour.plain_framebuffer);
  gl->BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
  gl->BlitFramebuffer(from.x, from.y, from.x + area.x, from.y + area.y, 0, 0, window_size.x, window_size.y, GL_COLOR_BUFFER_BIT, GL_LINEAR);
  gl->BindFramebuffer(GL_FRAMEBUFFER, 0);
}

void gpu_scene::finish() const {
  gl->Finish();
}

} // namespace tfx::platform
