#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>
#include "render/draw_list.h"

namespace {
void require(bool const ok, char const *const message) {
  if(!ok) throw std::runtime_error{message};
}
double area(tfx::render::draw_list const &list) {
  double total{0};
  for(size_t i{0}; i < list.triangles.size(); i += 3) {
    auto const &a{list.vertices[list.triangles[i]].position};
    auto const &b{list.vertices[list.triangles[i + 1]].position};
    auto const &c{list.vertices[list.triangles[i + 2]].position};
    total += std::abs((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x)) / 2;
  }
  return total;
}
} // anonymous namespace

int main() try {
  using namespace tfx;
  render::camera const view{
    .position{0, 0, 0}, .right{1, 0, 0}, .down{0, 1, 0}, .forward{0, 0, 1},
  };
  render::draw_list list;
  auto const add{[&](std::vector<vec2d> const &outline, int const mode, double const depth = 100){
    std::vector<models::model_vertex> vertices;
    for(auto const &point : outline) vertices.push_back({.position{point.x, point.y, depth}, .uv{0, 0}});
    models::primitive const face{.kind{models::primitive_kind::polygon}, .vertices{}, .colour{7}, .mode{mode}, .attachment_slot{}};
    list.polygon(face, vertices, view, 7, {}, nullptr, {});
  }};
  // Overlapping triangles would cover more than the outline encloses.
  std::vector<vec2d> arrow{{0, 0}, {10, 5}, {0, 10}, {4, 5}};
  std::vector<vec2d> bracket{{0, 0}, {9, 0}, {9, 3}, {3, 3}, {3, 6}, {9, 6}, {9, 9}, {0, 9}};
  for(bool const reversed : {false, true}) {
    for(auto const &[outline, expected] : {std::pair{&arrow, 30.0}, std::pair{&bracket, 63.0}}) {
      for(size_t start{0}; start != outline->size(); ++start) {
        list.begin();
        add(*outline, -1);
        require(list.triangles.size() == (outline->size() - 2) * 3, "a face lost or gained triangles");
        require(std::abs(area(list) - expected) < 1e-3, "a concave face was filled outside its outline");
        std::ranges::rotate(*outline, outline->begin() + 1);
      }
      if(!reversed) std::ranges::reverse(*outline);
    }
  }
  list.begin();
  add(arrow, -1);
  auto const before{list.triangles.size()};
  add(arrow, 10);
  require(list.triangles.size() == before && list.unsupported == 1, "a logical face was painted as a solid one");
  add(arrow, -1, 1);
  require(list.triangles.size() == before, "a face behind the near plane was kept");
  list.point({10, 10}, 100, 3, view, 9, -1);
  require(list.triangles.size() == before && list.points.size() == 6, "a light joined the painter's order");
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
