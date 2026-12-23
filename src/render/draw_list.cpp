#include "draw_list.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace tfx::render {
namespace {

// Place a pixel coordinate on the plane at this depth.
vec3d unproject(vec2d const &pixel, double const depth, camera const &view) {
  return {(pixel.x - view.projection_origin.x) * depth / view.focal_distance, (pixel.y - view.projection_origin.y) * depth / view.focal_distance, depth};
}
double cross(vec2d const &a, vec2d const &b, vec2d const &c) {
  return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

} // anonymous namespace

uint32_t draw_list::style(uint8_t const colour, int const mode, surface_kind const kind, unsigned int const remap) {
  return colour | static_cast<uint32_t>(mode + 1) << 8 | static_cast<uint32_t>(kind) << 12 | remap << 16;
}

void draw_list::begin() {
  vertices.clear();
  triangles.clear();
  occluders.clear();
  points.clear();
  pages.clear();
  remaps.clear();
  overlays.clear();
  live_panels.clear();
  page_index.clear();
  remap_index.clear();
  unsupported = 0;
}

unsigned int draw_list::page(std::span<uint8_t const> const texture) {
  auto const [entry, added]{page_index.try_emplace(texture.data(), static_cast<unsigned int>(pages.size()))};
  if(added) pages.push_back(texture);
  return entry->second;
}
unsigned int draw_list::remap_row(colour_map const *const remap) {
  auto const [entry, added]{remap_index.try_emplace(remap, static_cast<unsigned int>(remaps.size()))};
  if(added) remaps.push_back(remap);
  return entry->second;
}
unsigned int draw_list::panel(texture_overlay const &overlay) {
  auto const found{std::ranges::find_if(live_panels, [&](auto const &other){
    return other.texels.data() == overlay.texels.data() && other.patches.data() == overlay.patches.data() && other.source.data() == overlay.source.data();
  })};
  auto const index{static_cast<unsigned int>(found - live_panels.begin())};
  if(found == live_panels.end()) live_panels.push_back(overlay);
  return index;
}

void draw_list::append(draw_list const &other) {
  auto const first{static_cast<uint32_t>(vertices.size())};
  std::vector<uint32_t> page_map;
  std::vector<uint32_t> remap_map;
  std::vector<uint32_t> panel_map;
  for(auto const &texture : other.pages) page_map.push_back(page(texture));
  for(auto const *remap : other.remaps) remap_map.push_back(remap_row(remap));
  for(auto const &overlay : other.live_panels) panel_map.push_back(panel(overlay) + 1);
  vertices.insert(vertices.end(), other.vertices.begin(), other.vertices.end());
  if(!page_map.empty() || !remap_map.empty()) {
    for(size_t i{first}; i != vertices.size(); ++i) {
      auto &vertex{vertices[i]};
      if(auto const row{vertex.style >> 16}; row != no_remap) vertex.style = (vertex.style & 0xffffu) | remap_map[row] << 16;
      if((vertex.style >> 12 & 15u) != static_cast<uint32_t>(surface_kind::textured)) continue;
      auto const overlay{vertex.surface >> 16};
      vertex.surface = page_map[vertex.surface & 0xffffu] | (overlay ? panel_map[overlay - 1] : 0u) << 16;
    }
  }
  auto const join{[&](std::vector<uint32_t> &target, std::vector<uint32_t> const &source){
    auto const at{target.size()};
    target.resize(at + source.size());
    std::ranges::transform(source, target.begin() + static_cast<std::ptrdiff_t>(at), [&](uint32_t const index){return first + index;});
  }};
  join(triangles, other.triangles);
  join(occluders, other.occluders);
  join(points, other.points);
  unsupported += other.unsupported;
}

void draw_list::finish() {
  overlays.clear();
  for(auto const &overlay : live_panels) {
    auto &target{overlays.emplace_back(static_cast<size_t>(page_size.x * page_size.y * overlay_scale * overlay_scale))};
    for(int y{0}; y != page_size.y * overlay_scale; ++y) {
      for(int x{0}; x != page_size.x * overlay_scale; ++x) {
        auto const at{static_cast<unsigned int>(y / overlay_scale * page_size.x + x / overlay_scale)};
        target[static_cast<size_t>(y * page_size.x * overlay_scale + x)] = overlay.sample(at, (x + .5) / overlay_scale, (y + .5) / overlay_scale);
      }
    }
  }
}

void draw_list::vertex(models::model_vertex const &source, double const near_distance, vec2f const &uv, float const shade, uint32_t const packed, uint32_t const surface) {
  vertices.push_back({
    .position{vec3f{source.position}},
    .near_distance{static_cast<float>(near_distance * source.projection_scale)},
    .uv{vec2f{uv}},
    .shade{shade},
    .style{packed},
    .surface{surface},
  });
}

void draw_list::triangulate(std::span<models::model_vertex const> const polygon, uint32_t const first, bool const occludes) {
  auto const emit{[&](size_t const a, size_t const b, size_t const c){
    for(auto const index : {a, b, c}) {
      auto const vertex{first + static_cast<uint32_t>(index)};
      triangles.push_back(vertex);
      if(occludes) occluders.push_back(vertex);
    }
  }};
  auto const fan{[&]{
    for(size_t i{2}; i < polygon.size(); ++i) emit(0, i - 1, i);
  }};
  if(polygon.size() == 3) {
    fan();
    return;
  }
  // Drop the axis along which the face is most nearly flat.
  vec3d normal{0, 0, 0};
  for(size_t i{0}; i != polygon.size(); ++i) {
    auto const &a{polygon[i].position};
    auto const &b{polygon[(i + 1) % polygon.size()].position};
    normal += vec3d{(a.y - b.y) * (a.z + b.z), (a.z - b.z) * (a.x + b.x), (a.x - b.x) * (a.y + b.y)};
  }
  vec3d const size{std::abs(normal.x), std::abs(normal.y), std::abs(normal.z)};
  unsigned int const dropped{size.x > size.y && size.x > size.z ? 0u : size.y > size.z ? 1u : 2u};
  double const winding{normal[dropped] < 0 ? -1.0 : 1.0};
  auto const flat{[&](size_t const index){
    auto const &p{polygon[index].position};
    return dropped == 0 ? vec2d{p.y, p.z} : dropped == 1 ? vec2d{p.z, p.x} : vec2d{p.x, p.y};
  }};
  std::array<size_t, 64> remaining;
  size_t count{polygon.size()};
  bool convex{true};
  for(size_t i{0}; i != count && convex; ++i) convex = cross(flat(i), flat((i + 1) % count), flat((i + 2) % count)) * winding >= 0;
  if(convex || count > remaining.size()) {
    fan();
    return;
  }
  // Concave faces: cut off one ear at a time.
  for(size_t i{0}; i != count; ++i) remaining[i] = i;
  while(count > 3) {
    bool cut{false};
    for(size_t i{0}; i != count && !cut; ++i) {
      auto const before{remaining[(i + count - 1) % count]};
      auto const ear{remaining[i]};
      auto const after{remaining[(i + 1) % count]};
      auto const a{flat(before)};
      auto const b{flat(ear)};
      auto const c{flat(after)};
      if(cross(a, b, c) * winding < 0) continue;
      bool blocked{false};
      for(size_t j{0}; j != count && !blocked; ++j) {
        auto const other{remaining[j]};
        if(other == before || other == ear || other == after) continue;
        auto const p{flat(other)};
        if(p == a || p == b || p == c) continue;
        blocked = cross(a, b, p) * winding >= 0 && cross(b, c, p) * winding >= 0 && cross(c, a, p) * winding >= 0;
      }
      if(blocked) continue;
      emit(before, ear, after);
      std::copy(remaining.begin() + static_cast<std::ptrdiff_t>(i) + 1, remaining.begin() + static_cast<std::ptrdiff_t>(count), remaining.begin() + static_cast<std::ptrdiff_t>(i));
      --count;
      cut = true;
    }
    if(!cut) break;                                                            // Self-crossing remainder; paint what is left as a fan.
  }
  for(size_t i{2}; i < count; ++i) emit(remaining[0], remaining[i - 1], remaining[i]);
}

void draw_list::polygon(models::primitive const &source, std::span<models::model_vertex const> const camera_vertices, camera const &view, uint8_t const ink, std::span<uint8_t const> const texture, colour_map const *const remap, texture_overlay const &overlay) {
  if(camera_vertices.size() < 3) return;
  if(std::ranges::all_of(camera_vertices, [&](auto const &v){return v.position.z < view.near_distance * v.projection_scale;})) return;
  if(source.mode >= 10) {
    ++unsupported;
    return;
  }
  auto const first{static_cast<uint32_t>(vertices.size())};
  if(source.rounded && camera_vertices.size() == 4) {
    // The painter draws quarter arcs between the edge midpoints.
    std::vector<models::model_vertex> outline;
    int constexpr arc_steps{6};
    for(size_t i{0}; i != 4; ++i) {
      auto const &corner{camera_vertices[i]};
      auto const from{(camera_vertices[(i + 3) % 4].position + corner.position) * .5};
      auto const to{(camera_vertices[(i + 1) % 4].position + corner.position) * .5};
      for(int step{0}; step != arc_steps; ++step) {
        double const angle{step * std::numbers::pi / (2 * arc_steps)};
        auto point{corner};
        point.position = corner.position + (from - corner.position) * (1 - std::sin(angle)) + (to - corner.position) * (1 - std::cos(angle));
        outline.push_back(point);
      }
    }
    for(auto const &v : outline) vertex(v, view.near_distance, {0, 0}, 0, style(ink, source.mode, surface_kind::flat, no_remap), 0);
    triangulate(outline, first, false);
    return;
  }
  bool const textured{!texture.empty()};
  bool const shaded{!textured && std::ranges::all_of(camera_vertices, [](auto const &v){return v.shade >= 0;})};
  auto const row{remap && (textured || shaded) ? remap_row(remap) : no_remap};
  uint32_t surface{0};
  if(textured) {
    surface = page(texture);
    if(!overlay.empty()) surface |= (panel(overlay) + 1) << 16;
  }
  auto const kind{textured ? surface_kind::textured : shaded ? surface_kind::shaded : surface_kind::flat};
  // Sparse and random stipples only apply to flat faces.
  int const mode{kind != surface_kind::flat && source.mode >= 2 && source.mode <= 4 ? -1 : source.mode};
  auto const packed{style(ink, mode, kind, row)};
  for(auto const &v : camera_vertices) vertex(v, view.near_distance, vec2f{v.uv}, static_cast<float>(v.shade), packed, surface);
  triangulate(camera_vertices, first, true);
}

void draw_list::quad(vec3d const &centre, vec3d const &across, vec3d const &along, vec2f const &extent, float const shade, uint32_t const packed, std::vector<uint32_t> &target) {
  auto const first{static_cast<uint32_t>(vertices.size())};
  for(auto const &[x, y] : {std::pair{-1, -1}, std::pair{1, -1}, std::pair{1, 1}, std::pair{-1, 1}}) {
    vertices.push_back({
      .position{vec3f{centre + across * x + along * y}},
      .near_distance{0},
      .uv{extent.x * static_cast<float>(x), extent.y * static_cast<float>(y)},
      .shade{shade},
      .style{packed},
      .surface{0},
    });
  }
  for(auto const index : {0u, 1u, 2u, 0u, 2u, 3u}) target.push_back(first + index);
}

void draw_list::line(vec3d const &a, vec3d const &b, camera const &view, int const width, uint8_t const ink) {
  // Follow the painter's rounded end points, and cover both end pixels.
  auto const pixel{[&](vec3d const &point){
    auto const screen{view.project(point)};
    return vec2d{std::round(screen.x) + .5, std::round(screen.y) + .5};
  }};
  auto const from{pixel(a)};
  auto const to{pixel(b)};
  vec2d const delta{to - from};
  double const length{std::hypot(delta.x, delta.y)};
  vec2d const direction{length > 0 ? delta / length : vec2d{1, 0}};
  // Bresenham steps one pixel along the longer axis; match its coverage.
  double const half{width / 2.0 * std::max(std::abs(direction.x), std::abs(direction.y))};
  vec2d const side{-direction.y * half, direction.x * half};
  vec2d const cap{direction * (width / 2.0)};
  auto const first{static_cast<uint32_t>(vertices.size())};
  auto const packed{style(ink, -1, surface_kind::flat, no_remap)};
  auto const corner{[&](vec2d const &point, double const depth){
    vertices.push_back({
      .position{vec3f{unproject(point, depth, view)}}, .near_distance{0}, .uv{0, 0}, .shade{0}, .style{packed}, .surface{0},
    });
  }};
  corner(from - cap - side, a.z);
  corner(to + cap - side, b.z);
  corner(to + cap + side, b.z);
  corner(from - cap + side, a.z);
  for(auto const index : {0u, 1u, 2u, 0u, 2u, 3u}) triangles.push_back(first + index);
}

void draw_list::screen_line(vec2d const &a, vec2d const &b, camera const &view, uint8_t const ink) {
  double constexpr depth{4096};
  line(unproject(a, depth, view), unproject(b, depth, view), view, 1, ink);
}

void draw_list::circle(vec2<int> const &pixel, double const depth, double const radius, camera const &view, uint8_t const ink, int const mode) {
  if(mode >= 10) {
    ++unsupported;
    return;
  }
  double const extent{radius + 1};
  double const scale{extent * depth / view.focal_distance};
  quad(unproject({pixel.x + .5, pixel.y + .5}, depth, view), {scale, 0, 0}, {0, scale, 0}, {static_cast<float>(extent), static_cast<float>(extent)}, static_cast<float>(radius * radius), style(ink, mode, surface_kind::disc, no_remap), triangles);
}

void draw_list::point(vec2<int> const &pixel, double const depth, int const diameter, camera const &view, uint8_t const ink, int const mode) {
  double const offset{diameter % 2 ? .5 : 1.0};
  double const radius{diameter == 1 ? .5 : (diameter - .5) / 2};
  double const extent{diameter / 2.0 + .5};
  double const nearer{depth / 1.0001};                                         // Lights lie on the surfaces that carry them.
  double const scale{extent * nearer / view.focal_distance};
  quad(unproject({pixel.x + offset, pixel.y + offset}, nearer, view), {scale, 0, 0}, {0, scale, 0}, {static_cast<float>(extent), static_cast<float>(extent)}, static_cast<float>(radius * radius), style(ink, mode, surface_kind::disc, no_remap), points);
}

} // namespace tfx::render
