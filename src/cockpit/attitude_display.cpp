#include "attitude_display.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include "attitude_projection.h"
#include "presentation/drawing.h"
#include "render/sprites.h"
#include "vector_hud.h"

namespace tfx::cockpit {
namespace {

int word(int const value) {
  return math::signed_word(static_cast<uint16_t>(value));
}
int32_t wrapped_sum(int32_t const a, int32_t const b) {
  return std::bit_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

} // anonymous namespace

attitude_display::attitude_display(instrument_assets const &source, resources::archive const &game)
  : assets{source},
    heading_strip{resources::decode_sprites(game.read(assets.heading_bank)).at(0)},
    numbers{resources::decode_sprites(game.read(assets.pitch_bank))} {
  // Native 0x809e4: ten-degree steps use 1820 angle units, with three
  // wraparound entries on either side of the 36-point circle.
  unsigned int constexpr step{1820};
  unsigned int constexpr circle_steps{36};
  unsigned int constexpr padding{3};
  for(unsigned int index{0}; index != circle_steps; ++index) arc[index + padding] = math::rotate_words({4096, 0}, static_cast<math::angle>(index * step));
  for(unsigned int index{0}; index != padding; ++index) {
    arc[index] = arc[index + circle_steps];
    arc[index + circle_steps + padding] = arc[index + padding];
  }
}
vec2<int> attitude_display::draw_heading(render::software_renderer &renderer, attitude_display_state const &state, render::framebuffer *const coverage) const {
  // Native 0x80ffc, as called by the forward-HUD dispatcher. The scale
  // deliberately uses 183 units per degree and complements -heading.
  unsigned int const degrees{static_cast<uint16_t>(state.angles.y - 1) / 183u};
  int const displacement{degrees <= 180 ? -static_cast<int>(degrees / 2) : 180 - static_cast<int>(degrees / 2)};
  vec2<int> const low{std::max(0, word(heading_tape_left + state.offset.x)), std::max(0, word(1 + state.offset.y))};
  vec2<int> const high{std::min(319, word(heading_tape_right + state.offset.x)), std::min(199, word(86 + state.offset.y))};
  renderer.clipping = render::raster_clip::viewport(low, high);
  auto *const optical{renderer.output.hud_capture};
  double const tape_heading{optical ? (state.display_angles ? state.display_angles->y : render::angle_radians(state.angles.y))
                                    : -displacement / heading_pixels_per_radian};
  if(optical) {
    optical->sprite(heading_strip, {heading_tape_centre - tape_heading * heading_pixels_per_radian + state.offset.x, 6.0 + state.offset.y}, renderer.clipping);
  } else {
    render::draw_sprite(renderer.output, heading_strip, {static_cast<uint16_t>(heading_tape_centre + displacement + state.offset.x), static_cast<uint16_t>(6 + state.offset.y)}, coverage, renderer.clipping);
  }
  if(state.waypoint_bearing) {
    auto const chevron{waypoint_chevron(*state.waypoint_bearing, tape_heading)};
    for(size_t i{1}; i < chevron.size(); ++i) {
      vec2d const from{chevron[i - 1] + vec2d{state.offset}};
      vec2d const to{chevron[i] + vec2d{state.offset}};
      if(optical) {
        optical->line(from, to, low, high);
      } else {
        vec2<int> const a{static_cast<int>(std::lround(from.x)), static_cast<int>(from.y)};
        vec2<int> const b{static_cast<int>(std::lround(to.x)), static_cast<int>(to.y)};
        presentation::draw_clipped_line(renderer.output, vec2<int>{a}, vec2<int>{b}, low, high, 6);
        if(coverage) presentation::draw_clipped_line(*coverage, vec2<int>{a}, vec2<int>{b}, low, high, 255);
      }
    }
  }
  return {std::min(319, word(214 + state.offset.x)), std::min(199, word(77 + state.offset.y))};
}
void attitude_display::draw_pitch(render::software_renderer &renderer, attitude_display_state const &state, render::framebuffer *const coverage, vec2<int> const &line_limit) const {
  // Native 0x80ab8 and the separate sky/HUD projection setter 0xc82b9.
  // This two-angle matrix is distinct from the model renderer's view matrix.
  auto const sine{math::sine_q15};
  auto const cosine{math::cosine_q15};
  int const pitch{state.projection_angles.x};
  int const roll{state.projection_angles.y};
  vec2<int32_t> const depth{-sine(pitch), cosine(pitch)};
  vec2<int32_t> const horizontal{(sine(pitch + roll) >> 1) - (sine(pitch - roll) >> 1), (cosine(pitch - roll) >> 1) - (cosine(pitch + roll) >> 1)};
  vec2<int32_t> const vertical{(cosine(pitch + roll) >> 1) + (cosine(pitch - roll) >> 1), (sine(pitch + roll) >> 1) + (sine(pitch - roll) >> 1)};
  vec2<int> const low{std::max(0, word(100 + state.offset.x)), std::max(0, word(15 + state.offset.y))};
  vec2<int> const high{std::min(line_limit.x, word(220 + state.offset.x)), std::min(line_limit.y, word(120 + state.offset.y))};
  renderer.clipping = render::raster_clip::viewport(low, high);
  auto const display_angles{state.display_angles ? vec3d{*state.display_angles} : render::angle_radians(state.angles)};
  vec2d const display_projection{state.display_projection_angles ? vec2d{*state.display_projection_angles} : vec2d{render::angle_radians(state.projection_angles.x), render::angle_radians(state.projection_angles.y)}};
  unsigned int const first{renderer.output.hud_capture ? pitch_mark_first(display_angles.x) : state.angles.x / 1820 + 1};
  uint8_t constexpr colour{6};
  for(unsigned int ordinal{0}; ordinal != 5; ++ordinal) {
    unsigned int const index{first + ordinal};
    auto const &mark{assets.pitch_marks.at(index)};
    auto const &point{arc.at(index)};
    int32_t const divisor{std::max(16, wrapped_sum(point.y * depth.x, point.x * depth.y) >> 16)};
    auto const project{[&](vec2<int32_t> const &axis, int const centre){
      int32_t const numerator{wrapped_sum(point.y * axis.x, point.x * axis.y) >> 8};
      double constexpr original_focal_distance{render::projection_focal_length(render::aperture::normal)};
      int const displacement{state.focal_distance == original_focal_distance ? numerator / divisor : static_cast<int>(std::lround(numerator / static_cast<double>(divisor) * state.focal_distance / original_focal_distance))};
      return word(std::clamp(displacement, -32000, 32000) + centre);
    }};
    vec2<int> const origin{word(project(horizontal, state.projection_origin.x) + state.offset.x), project(vertical, state.projection_origin.y)};
    auto const rotate{[&](vec2<int16_t> const &vertex){
      auto const rotated{math::rotate_words(vertex, state.angles.z)};
      return vec2<int>{word(rotated.x + origin.x), word(rotated.y + origin.y)};
    }};
    if(renderer.output.hud_capture) {
      auto const centre{pitch_mark_position(index, display_projection, {static_cast<double>(state.projection_origin.x + state.offset.x), static_cast<double>(state.projection_origin.y)}, state.focal_distance)};
      auto const [sine, cosine] = render::sin_cos(display_angles.z);
      auto const rotate_precise{[&](vec2<int16_t> const &v){
        return centre + vec2d{v.x * cosine - v.y * sine, v.x * sine + v.y * cosine};
      }};
      for(unsigned side{0}; side < 2; ++side) {
        for(unsigned segment{0}; segment < 2; ++segment) {
          auto const start{side * 3 + segment};
          renderer.output.hud_capture->line(rotate_precise(mark.vertices[start]), rotate_precise(mark.vertices[start + 1]), low, high, mark.dashed ? 0xaa : 255);
        }
      }
      if(mark.label != -1) {
        for(int side : {-35, 38}) renderer.output.hud_capture->sprite(numbers.at(static_cast<unsigned>(mark.label)), rotate_precise({static_cast<int16_t>(side), 0}), renderer.clipping);
      }
      continue;
    }
    for(unsigned int side{0}; side != 2; ++side) {
      for(unsigned int segment{0}; segment != 2; ++segment) {
        unsigned int const start{side * 3 + segment};
        auto const from{rotate(mark.vertices[start])};
        auto const to{rotate(mark.vertices[start + 1])};
        auto const paint{[&](render::framebuffer &target, uint8_t const ink){
          if(mark.dashed) {
            presentation::draw_patterned_line(target, vec2<int>{from}, vec2<int>{to}, low, high, ink, 0xaa);
          } else {
            presentation::draw_clipped_line(target, vec2<int>{from}, vec2<int>{to}, low, high, ink);
          }
        }};
        paint(renderer.output, colour);
        if(coverage) paint(*coverage, 255);
      }
    }
    if(mark.label != -1) {
      for(int const side : {-35, 38}) {
        auto const centre{rotate({static_cast<int16_t>(side), 0})};
        render::draw_sprite(renderer.output, numbers.at(static_cast<unsigned int>(mark.label)), {static_cast<uint16_t>(centre.x), static_cast<uint16_t>(centre.y)}, coverage, renderer.clipping);
      }
    }
  }
}

} // namespace tfx::cockpit
