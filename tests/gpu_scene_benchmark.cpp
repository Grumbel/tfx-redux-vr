#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>
#include "platform/gl_functions.h"                                             // Before other OpenGL headers.
#include "missions/initialisation.h"
#include "platform/gpu_scene.h"
#include "render/horizon.h"
#include "render/view_settings.h"
#include "world/scene.h"

// Compares the software and hardware painters on the scene that
// redux_render_benchmark uses, plus the three player aircraft.
int main(int const original_argc, char const *const original_argv[]) try {
  bool embedded{false};
  std::vector<std::string> arguments;
  for(int i{1}; i < original_argc; ++i) {
    if(std::string{original_argv[i]} == "--es") embedded = true;
    else arguments.emplace_back(original_argv[i]);
  }
  if(arguments.empty() || arguments.size() > 6 || arguments.size() == 4) throw std::runtime_error{"usage: gpu_scene_benchmark DATA_DIR [DISTANCE [FRAMES [WIDTH HEIGHT [OUTPUT_PREFIX]]]] [--es]"};
  auto const number{[&](size_t const index, int const fallback){return arguments.size() > index ? std::stoi(arguments[index]) : fallback;}};
  if(!glfwInit()) throw std::runtime_error{"no display"};
  glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
  glfwWindowHint(GLFW_CLIENT_API, embedded ? GLFW_OPENGL_ES_API : GLFW_OPENGL_API);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, embedded ? 0 : 3);
  if(!embedded) {
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
  }
  std::unique_ptr<GLFWwindow, decltype(&glfwDestroyWindow)> const window{glfwCreateWindow(64, 64, "GPU scene benchmark", nullptr, nullptr), glfwDestroyWindow};
  if(!window) throw std::runtime_error{"no suitable OpenGL context"};
  glfwMakeContextCurrent(window.get());

  std::filesystem::path const directory{arguments[0]};
  tfx::resources::archive const game{tfx::resources::find_game_archive(directory)};
  tfx::resources::executable_tables const tables{directory / "TFX.DAT"};
  tfx::world::mission const mission{game, "miss501"};
  auto const setup{tfx::missions::initialise(mission.script)};
  tfx::world::environment const environment{game, mission.grid_name(), setup.environment};
  tfx::world::assets assets{game};
  tfx::world::scene scene{environment, assets};
  tfx::render::view_settings settings;
  settings.lod_scale = 0;
  settings.draw_distance = static_cast<unsigned int>(number(1, 16));
  int const frames{std::max(1, number(2, 30))};
  settings.resolution = {number(3, 1920), number(4, 1080)};
  auto const source{tfx::render::inspection_camera(vec3d{setup.start.position} + vec3d{0, -700, 0}, .7, -.24)};
  auto const view{tfx::render::scene_camera(source, settings)};
  scene.set_visual_lod_scale(settings.lod_scale);
  double offset{-45};
  for(auto const *aircraft : {"efa", "f_117a", "f_22"}) {
    scene.create_actor(aircraft, source.position + source.forward * 130 + source.right * offset + source.down * 12, {0, static_cast<tfx::math::angle>(9000 + offset * 180), 2500}, true);
    offset += 45;
  }
  tfx::render::software_renderer renderer{tables};
  renderer.output.resize(settings.resolution);
  renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, vec2<int>{view.viewport_maximum});     // As in flight.
  tfx::render::draw_list list;
  tfx::platform::gpu_scene hardware{embedded ? tfx::platform::graphics_api::opengl_es : tfx::platform::graphics_api::opengl};
  tfx::render::framebuffer image;

  using clock = std::chrono::steady_clock;
  auto const measure{[&](auto const &work){
    work();
    work();
    std::vector<double> samples;
    for(int i{0}; i != frames; ++i) {
      auto const begin{clock::now()};
      work();
      samples.push_back(std::chrono::duration<double, std::milli>{clock::now() - begin}.count());
    }
    std::ranges::nth_element(samples, samples.begin() + frames / 2);
    return samples[static_cast<size_t>(frames / 2)];
  }};
  auto const software{measure([&]{
    tfx::render::paint_horizon(renderer.output, view, 0);
    scene.draw(renderer, view, settings.draw_distance);
  })};
  auto const reference{renderer.output};
  renderer.recording = &list;
  renderer.recording_view = &view;
  auto const record_scene{[&]{
    list.begin();
    scene.draw(renderer, view, settings.draw_distance);
  }};
  scene.set_recording_threads(1);
  auto const record_alone{measure(record_scene)};
  auto const alone_vertices{list.vertices};
  auto const alone_triangles{list.triangles};
  auto const alone_points{list.points};
  scene.set_recording_threads(0);
  auto const record{measure(record_scene)};
  // Page and remap numbers are assigned in paint order, so the lists match exactly.
  if(!std::ranges::equal(std::as_bytes(std::span{list.vertices}), std::as_bytes(std::span{alone_vertices})) || list.triangles != alone_triangles || list.points != alone_points) throw std::runtime_error{"threads changed the recorded scene"};
  auto const one_view{measure([&]{
    hardware.upload(list);
    hardware.draw(list, view, 0, settings.resolution);
    hardware.finish();
  })};
  auto const two_views{measure([&]{
    hardware.upload(list);
    hardware.draw(list, view, 0, settings.resolution, {-.1f, 0, 0});
    hardware.draw(list, view, 0, settings.resolution, {.1f, 0, 0});
    hardware.finish();
  })};
  // Antialiased direct colour, as for a headset with a small eye separation.
  double headset{0};
  if(!embedded) {
    tfx::platform::gl_functions const gl;
    std::array<GLuint, 2> eyes{};
    gl.GenTextures(2, eyes.data());
    for(auto const texture : eyes) {
      gl.BindTexture(GL_TEXTURE_2D, texture);
      gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      gl.TexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, settings.resolution.x, settings.resolution.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    }
    hardware.upload_colours(tfx::render::decode_palette(game.read("colours/" + environment.lighting.palette_name + ".col")));
    vec2d const reach{vec2d{settings.resolution} / (2 * view.focal_distance)};
    headset = measure([&]{
      hardware.upload(list);
      for(unsigned int i{0}; i != eyes.size(); ++i) hardware.draw_eye(list, view, {.rotation{}, .position{i ? .032 : -.032, 0, 0}, .low{-reach}, .high{vec2d{reach}}}, 0, {}, eyes[i], settings.resolution);
      hardware.finish();
    });
    gl.DeleteTextures(2, eyes.data());
  }
  hardware.draw(list, view, 0, settings.resolution);
  auto const readback{measure([&]{hardware.read(image);})};

  auto const colours{tfx::render::decode_palette(game.read("colours/" + environment.lighting.palette_name + ".col"))};
  size_t same{0};
  size_t close{0};
  double error{0};
  for(size_t i{0}; i != image.pixels.size(); ++i) {
    auto const a{colours[reference.pixels[i]]};
    auto const b{colours[image.pixels[i]]};
    int const difference{std::max({std::abs(a.x - b.x), std::abs(a.y - b.y), std::abs(a.z - b.z)})};
    same += reference.pixels[i] == image.pixels[i];
    close += difference <= 16;
    error += difference;
  }
  double const total{static_cast<double>(image.pixels.size())};
  std::cout << settings.resolution.x << 'x' << settings.resolution.y << ", radius " << settings.draw_distance << (embedded ? ", OpenGL ES" : ", OpenGL") << ": "
            << scene.primitives_drawn << " primitives, " << list.triangles.size() / 3 << " triangles, " << list.points.size() / 6 << " points, " << list.unsupported << " unsupported\n"
            << "Median ms: software " << software << " | record " << record_alone << " on one thread, " << record << " on all" << ", GPU one view " << one_view << ", two views " << two_views << ", headset " << headset << ", readback " << readback << '\n'
            << "Pixels: " << 100 * static_cast<double>(same) / total << "% identical, " << 100 * static_cast<double>(close) / total << "% within 16 levels, mean difference " << error / total << '\n';
  if(arguments.size() == 6) {
    reference.screenshot(arguments[5] + "-software.lbm", colours);
    image.screenshot(arguments[5] + "-gpu.lbm", colours);
  }
  for(auto const &warning : scene.warnings) std::cerr << "Scene note: " << warning << '\n';
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
