#pragma once

#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>
#include "models/shape.h"
#include "render/camera.h"
#include "render/colour_remap.h"
#include "render/texture_overlay.h"

namespace tfx::render {

enum class surface_kind : uint32_t {
  flat,
  shaded,
  textured,
  disc
};

// Camera space with x right, y down and z forward, before clipping. Colours
// stay palette indices, and the triangle order is the authored paint order.
struct draw_vertex {
  vec3f position;
  float near_distance;
  vec2f uv;                                                                    // Texels, or a disc's pixel offset from its centre.
  float shade;                                                                 // Palette index of a shaded face, or a disc's squared radius.
  uint32_t style;                                                              // See draw_list::style().
  uint32_t surface;                                                            // Texture page, then one-based overlay in the upper half.
};
static_assert(sizeof(draw_vertex) == 36);

// One frame's scene for a hardware renderer. Borrows texture and remap data
// until the next begin(); overlays are resampled into its own storage.
class draw_list {
public:
  static unsigned int constexpr no_remap{255};
  static int constexpr overlay_scale{2};                                       // Overlay texels per atlas texel.
  static vec2<int> constexpr page_size{256, 192};

private:
  std::unordered_map<uint8_t const *, unsigned int> page_index;
  std::unordered_map<colour_map const *, unsigned int> remap_index;
  std::vector<texture_overlay> live_panels;                                    // Many cockpit faces share each one.
  unsigned int page(std::span<uint8_t const> texture);
  unsigned int remap_row(colour_map const *remap);
  unsigned int panel(texture_overlay const &overlay);
  void vertex(models::model_vertex const &source, double near_distance, vec2f const &uv, float shade, uint32_t style, uint32_t surface);
  void quad(vec3d const &centre, vec3d const &across, vec3d const &along, vec2f const &extent, float shade, uint32_t style, std::vector<uint32_t> &target);
  void triangulate(std::span<models::model_vertex const> polygon, uint32_t first, bool occludes);
  static uint32_t style(uint8_t colour, int mode, surface_kind kind, unsigned int remap);

public:
  std::vector<draw_vertex> vertices;
  std::vector<uint32_t> triangles;                                             // Painted in order, without a depth test.
  std::vector<uint32_t> occluders;                                             // The subset that can hide point sprites.
  std::vector<uint32_t> points;                                                // Painted last, behind nearer occluders.
  std::vector<std::span<uint8_t const>> pages;
  std::vector<colour_map const *> remaps;
  std::vector<std::vector<uint16_t>> overlays;
  unsigned int unsupported{0};                                                 // Logical XOR/AND/OR faces, which need the destination.

  void begin();
  // Adds a list that was recorded separately, painted after this one.
  void append(draw_list const &other);
  // Resamples the live panels while their borrowed sources are still valid.
  void finish();
  void polygon(models::primitive const &source, std::span<models::model_vertex const> camera_vertices, camera const &view, uint8_t ink, std::span<uint8_t const> texture, colour_map const *remap, texture_overlay const &overlay);
  void line(vec3d const &a, vec3d const &b, camera const &view, int width, uint8_t ink);
  // Screen-space positions, for marks that were measured after projection.
  void screen_line(vec2d const &a, vec2d const &b, camera const &view, uint8_t ink);
  // Covers offsets up to radius from the centre pixel.
  void circle(vec2<int> const &pixel, double depth, double radius, camera const &view, uint8_t ink, int mode);
  void point(vec2<int> const &pixel, double depth, int diameter, camera const &view, uint8_t ink, int mode);
};

} // namespace tfx::render
