#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "render/clipping.h"
#include "render/horizon.h"
#include "render/integer_model_polygon.h"
#include "render/model_point.h"
#include "render/point_size.h"
#include "render/view_settings.h"

namespace {
void require(bool const value, char const *message) {
  if(!value) throw std::runtime_error{message};
}
}

int main() try {
  using tfx::render::aperture;
  using tfx::render::camera;
  using tfx::render::composite_interface;
  using tfx::render::framebuffer;
  using tfx::render::inspection_camera;
  using tfx::render::instrument_camera;
  using tfx::render::interface_layout;
  using tfx::render::model_facing;
  using tfx::render::paint_horizon;
  using tfx::render::raster_clip;
  using tfx::render::scene_camera;
  using tfx::render::screen_width;
  using tfx::render::view_settings;
  auto const clip{raster_clip::pixels({0, 0}, {1000, 602})};
  require(clip.glyph_limit == vec2<int>{1001, 603}, "last render column or row was excluded");
  framebuffer image;
  image.resize({1001, 603});
  require(image.pixels.size() == 1001u * 603u, "non-integer render dimensions were lost");
  auto point_view{inspection_camera({0, 0, 0}, 0, 0)};
  for(auto const &size : {vec2<int>{1920, 1200}, vec2<int>{3840, 2160}, vec2<int>{5120, 2160}}) {
    tfx::models::primitive point{
      .kind{tfx::models::primitive_kind::point}, .vertices{}, .colour{32}, .pixel_size{1}, .attachment_slot{},
    };
    for(double focal : {size.x * .15, size.x * .5}) {
      point_view.focal_distance = focal;
      point_view.max_aircraft_dot_size = 5;
      point.point_role = tfx::models::point_role::aircraft;
      require(tfx::render::point_diameter(point, size, point_view, 12000) == 5, "aircraft marker exceeds its five-pixel cap or changes with FOV");
      point_view.max_aircraft_dot_size = 3;
      require(tfx::render::point_diameter(point, size, point_view, 12000) == 3, "aircraft marker ignored the smaller cap");
      point.point_role = tfx::models::point_role::particle;
      require(std::lround(tfx::render::point_diameter(point, size, point_view, 12000)) == (size.y == 1200 ? 6 : 11), "distant missile smoke shrank below one scaled VGA pixel");
    }
  }
  // A distant city still reads as two classes of lamps at high resolutions.
  for(auto const &size : {vec2<int>{1920, 1200}, vec2<int>{3840, 2160}}) {
    tfx::models::primitive lamp{
      .kind{tfx::models::primitive_kind::point}, .vertices{}, .colour{16}, .pixel_size{1}, .attachment_slot{},
    };
    for(double const focal : {size.x * .4, size.x * .8}) {
      point_view.focal_distance = focal;
      lamp.pixel_size = 1;
      auto const small{std::lround(tfx::render::point_diameter(lamp, size, point_view, 100000))};
      lamp.pixel_size = 2;
      auto const large{std::lround(tfx::render::point_diameter(lamp, size, point_view, 100000))};
      require(small >= (size.y == 2160 ? 5 : 3) && large > small, "distant light sizes collapsed");
      require(large <= (size.y == 2160 ? 8 : 5), "distant light obscures nearby detail");
    }
  }
  bool rejected{false};
  try {
    image.resize({0, 100});
  } catch(std::invalid_argument const &) {
    rejected = true;
  }
  require(rejected, "zero width was accepted");
  framebuffer ui;
  ui.pixels.fill(7);
  ui.track_writes();
  // Equal-colour and opaque-black writes must remain visible over a different
  // high-resolution background; comparing before/after colours cannot do this.
  ui.write(100 * screen_width + 160, 7);
  ui.write(101 * screen_width + 160, 0);
  image.pixels.fill(42);
  composite_interface(image, ui);
  require(std::ranges::count(image.pixels, 7) > 0 && std::ranges::count(image.pixels, 0) > 0, "UI opacity was inferred from colour differences");
  require(image.pixels.front() == 42, "unpainted UI obscured the scene");
  camera source{
    .position{0, -1000, 0},
    .right{1, 0, 0},
    .down{0, 1, 0},
    .forward{0, 0, 1},
  };
  view_settings settings{
    .resolution{1600, 900},
    .field_of_view{90},
    .draw_distance{0},
    .max_aircraft_dot_size{2},
  };
  auto view{scene_camera(source, settings)};
  require(view.max_aircraft_dot_size == 2, "main camera did not take the configured aircraft dot cap");
  require(std::abs(view.focal_distance - 800) < 1e-8, "horizontal FOV does not describe the actual target width");
  auto const a{view.project({100, 0, 1000})};
  auto const b{view.project({0, 100, 1000})};
  require(std::abs((a.x - view.projection_origin.x) - (b.y - view.projection_origin.y)) < 1e-8, "projection stretches pixels on a widescreen target");
  require(std::isinf(view.far_distance), "whole-map rendering retained a far plane");
  // Rotating the eye cannot change which side of a stationary plane it is
  // on. Test fronts and backs with zero, one, two and three vertices behind
  // the eye, for both polygon culling and model drawing-order branches.
  std::array<vec3d, 3> const plane{{{-100, -100, 200}, {100, -100, 200}, {100, 100, 200}}};
  unsigned int behind_cases{0};
  for(double yaw : {0., 1.3, 2., 3.14}) {
    for(double pitch : {-.4, 0., .4}) {
      auto const eye{inspection_camera({0, 0, 0}, yaw, pitch)};
      std::array<tfx::models::model_vertex, 3> vertices;
      unsigned behind{0};
      for(unsigned i{0}; i < 3; ++i) {
        vertices[i].position = eye.transform(plane[i]);
        behind += vertices[i].position.z < 0;
      }
      behind_cases |= 1u << behind;
      for(auto purpose : {tfx::models::facing_test::polygon, tfx::models::facing_test::branch}) {
        require(model_facing(vertices, view, purpose) == true, "head turn culled a front-facing plane");
        std::swap(vertices[0], vertices[2]);
        require(model_facing(vertices, view, purpose) == false, "head turn exposed a back-facing plane");
        std::swap(vertices[0], vertices[2]);
      }
    }
  }
  require(behind_cases == 15, "face test did not cover every behind-eye vertex count");
  source.opening = aperture::missile_nose;
  require(std::abs(scene_camera(source, settings).focal_distance - 400) < 1e-8, "missile camera did not retain its wider FOV");
  source.opening = aperture::normal;
  source.projection_origin = {44, 150};
  source.focal_distance = 256;
  auto const region{instrument_camera(source, settings, {20, 135}, {70, 169})};
  require(region && region->size.x > 51 && region->size.y > 35, "MFD kept its original small raster");
  require(region->view.max_aircraft_dot_size == 2, "MFD camera did not take the configured aircraft dot cap");
  require(std::isinf(region->view.far_distance), "MFD retained its local draw-distance limit");
  interface_layout const layout{settings.resolution};
  auto const local{region->view.project({2, 3, 100}) + vec2d{region->position}};
  auto const expected{layout.project(source.project({2, 3, 100}))};
  require((local - expected).length_sq() < 1e-12, "MFD raster scaling changed camera framing");
  require(!instrument_camera(source, settings, {20, 240}, {70, 269}), "offscreen MFD allocated a visible target");
  image.resize(settings.resolution);
  paint_horizon(image, view, 0);
  require(image.pixels[10] >= 240 && image.pixels.back() < 240, "wide-FOV horizon lost its sky/ground division");
  for(int y{0}; y + .5 < view.projection_origin.y; ++y) {
    auto const row{image.pixels.begin() + y * image.size.x};
    require(std::all_of(row, row + image.size.x, [row](uint8_t const pixel){return pixel == *row;}), "level sky band curves towards the screen edges");
  }
  // Compare each pixel with the original sky profile after undoing the bank.
  // Ground colours still follow the radial distance to the ground plane.
  for(auto const &size : {vec2<int>{320, 200}, vec2<int>{1001, 603}}) {
    settings.resolution = size;
    settings.field_of_view = 120;
    for(int pose{0}; pose != 12; ++pose) {
      double const pitch{-1.5 + pose * .28};
      auto source{inspection_camera({0, pose < 6 ? -1000.0 : -20000.0, 0}, .7, pitch)};
      double const bank{pose * .63};
      auto const right{source.right};
      source.right = right * std::cos(bank) + source.down * std::sin(bank);
      source.down = source.down * std::cos(bank) - right * std::sin(bank);
      auto const camera{scene_camera(source, settings)};
      image.resize(size);
      paint_horizon(image, camera, 1374);
      double const height{std::max(100.0, -camera.position.y / 4)};
      std::array<vec2d, 10> const bands{{{698, 21998}, {940, 21979}, {1270, 21963}, {1714, 21933}, {2315, 21878}, {3119, 21778}, {4198, 21595}, {5638, 21265}, {7542, 20666}, {10013, 19509}}};
      std::array<double, bands.size()> elevations{};
      for(size_t i{0}; i < bands.size(); ++i) elevations[i] = std::atan2(bands[i].x - height - 350, bands[i].y);
      for(int y{0}; y < size.y; ++y) {
        for(int x{0}; x < size.x; ++x) {
          uint8_t expected{0};
          if(y <= camera.viewport_maximum.y) {
            auto const ray{camera.forward + camera.down * ((y + .5 - camera.projection_origin.y) / camera.focal_distance) + camera.right * ((x + .5 - camera.projection_origin.x) / camera.focal_distance)};
            if(ray.y > 0) {
              double const horizontal{std::hypot(ray.x, ray.z)};
              expected = static_cast<uint8_t>(224 + std::clamp(static_cast<int>(std::min(16.0, (height * horizontal / ray.y + 1374) / 1375)), 0, 15));
            } else {
              double const down{(x + .5 - camera.projection_origin.x) * std::sin(bank) + (y + .5 - camera.projection_origin.y) * std::cos(bank)};
              double const elevation{pitch - std::atan(down / camera.focal_distance)};
              expected = 240;
              for(double const edge : elevations) {
                if(elevation >= edge) ++expected;
              }
            }
          }
          require(image.pixels[static_cast<size_t>(y * size.x + x)] == expected, "horizon span differs from independent pixel ray");
        }
      }
    }
  }
  std::cout << "Variable targets, square-pixel FOV, explicit UI opacity and wide horizon passed\n";
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
