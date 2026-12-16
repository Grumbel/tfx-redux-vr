#include "graphics.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <format>
#include <fstream>
#include <sstream>

namespace tfx::configuration {
namespace {
std::array<std::string_view, 7> constexpr names{"RESOLUTION", "WINDOW_SCALE", "FOV", "DRAW_DISTANCE", "LOD_SCALE", "MAX_AIRCRAFT_DOT_SIZE", "WAYPOINT_CHEVRON"};
// Indexed by the original CONTROL device numbers.
std::array<std::string_view, 3> constexpr control_names{"keyboard", "joystick", "mouse"};
std::string_view trim(std::string_view text) {
  auto const begin{text.find_first_not_of(" \t\r\n")};
  if(begin == text.npos) return {};
  return text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
}
std::string lower(std::string_view text) {
  std::string result{text};
  for(auto &c : result) {
    if(c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return result;
}
unsigned int integer(std::string_view text) {
  unsigned int result{0};
  auto const [end, error]{std::from_chars(text.data(), text.data() + text.size(), result)};
  if(error != std::errc{} || end != text.data() + text.size()) throw std::invalid_argument{"Enter a whole number."};
  return result;
}
double number(std::string_view text) {
  double result{0};
  auto const [end, error]{std::from_chars(text.data(), text.data() + text.size(), result)};
  if(error != std::errc{} || end != text.data() + text.size() || !std::isfinite(result)) throw std::invalid_argument{"Enter a finite number."};
  return result;
}
} // anonymous namespace
flight::control_source parse_flight_control(std::string_view const name) {
  auto const found{std::ranges::find(control_names, name)};
  if(found == control_names.end()) throw std::invalid_argument{"control must be keyboard, mouse or joystick"};
  return static_cast<flight::control_source>(found - control_names.begin());
}
void set_graphics_value(graphics_settings &settings, graphics_field const field, std::string_view value) {
  auto next{settings};
  value = trim(value);
  switch(field) {
  case graphics_field::resolution:
    {
    auto const text{lower(value)};
    if(text == "auto") {
      next.video.automatic_resolution = true;
      break;
    }
    auto const separator{text.find('x')};
    if(separator == text.npos) throw std::invalid_argument{"Use AUTO or WIDTHxHEIGHT."};
    auto const width{integer(std::string_view{text}.substr(0, separator))};
    auto const height{integer(std::string_view{text}.substr(separator + 1))};
    if(width == 0 || height == 0 || width > 16384 || height > 16384) throw std::invalid_argument{"Size must be 1 to 16384 per side."};
    if(static_cast<uint64_t>(width) * height > 64 * 1024 * 1024) throw std::invalid_argument{"Size must be at most 64M pixels."};
    next.video.resolution = {static_cast<int>(width), static_cast<int>(height)};
    next.video.automatic_resolution = false;
    break;
  }
  case graphics_field::window_scale:
    {
    auto const text{lower(value)};
    auto const parsed{text == "fit" ? 0u : integer(value)};
    if(parsed > 16) throw std::invalid_argument{"Window scale must be 0 to 16."};
    next.window_scale = parsed;
    break;
  }
  case graphics_field::field_of_view:
    {
    auto const parsed{number(value)};
    if(parsed < 10 || parsed > 170) throw std::invalid_argument{"FOV must be 10 to 170 degrees."};
    next.video.field_of_view = parsed;
    break;
  }
  case graphics_field::draw_distance:
    {
    auto const parsed{lower(value) == "infinite" ? 0u : integer(value)};
    if(parsed > 10000) throw std::invalid_argument{"Distance must be 0 to 10000."};
    next.video.draw_distance = parsed;
    break;
  }
  case graphics_field::lod_scale:
    {
    auto const parsed{number(value)};
    if(parsed < 0 || parsed > 100) throw std::invalid_argument{"LOD scale must be 0 to 100."};
    next.video.lod_scale = parsed;
    break;
  }
  case graphics_field::max_aircraft_dot_size:
    {
    auto const parsed{integer(value)};
    if(parsed == 0) throw std::invalid_argument{"Aircraft dot size must be at least 1 pixel."};
    next.video.max_aircraft_dot_size = parsed;
    break;
  }
  case graphics_field::waypoint_chevron:
    {
    auto const parsed{lower(value)};
    if(parsed == "on" || parsed == "1") next.video.waypoint_chevron = true;
    else if(parsed == "off" || parsed == "0") next.video.waypoint_chevron = false;
    else throw std::invalid_argument{"Waypoint chevron must be ON or OFF."};
    break;
  }
  }
  settings = next;
}
std::string graphics_value(graphics_settings const &settings, graphics_field const field) {
  switch(field) {
  case graphics_field::resolution:
    return settings.video.automatic_resolution ? "AUTO" : std::format("{}x{}", settings.video.resolution.x, settings.video.resolution.y);
  case graphics_field::window_scale:
    return settings.window_scale ? std::to_string(settings.window_scale) : "FIT";
  case graphics_field::field_of_view:
    return std::format("{:.6g}", settings.video.field_of_view);
  case graphics_field::draw_distance:
    return settings.video.draw_distance ? std::to_string(settings.video.draw_distance) : "INFINITE";
  case graphics_field::lod_scale:
    return std::format("{:.6g}", settings.video.lod_scale);
  case graphics_field::max_aircraft_dot_size:
    return std::to_string(settings.video.max_aircraft_dot_size);
  case graphics_field::waypoint_chevron:
    return settings.video.waypoint_chevron ? "ON" : "OFF";
  }
  throw std::invalid_argument{"Unknown graphics option."};
}
graphics_settings parse_graphics(std::string_view text) {
  if(text.size() > 4096) throw std::runtime_error{"REDUX.CFG is too large"};
  graphics_settings result;
  while(!text.empty()) {
    auto const end{text.find('\n')};
    auto const line{trim(text.substr(0, end))};
    auto const equals{line.find('=')};
    if(!line.empty() && line.front() != '#' && equals != line.npos) {
      auto const key{trim(line.substr(0, equals))};
      auto const value{trim(line.substr(equals + 1))};
      if(key == "MUSIC_ENGINE") result.audio.engine = parse_music_engine(value);
      if(key == "SOUND_VOLUME" || key == "MUSIC_VOLUME") {
        auto const level{integer(value)};
        if(level > 100) throw std::invalid_argument{std::string(key) + " must be between 0 and 100."};
        (key == "SOUND_VOLUME" ? result.audio.sound_volume : result.audio.music_volume) = static_cast<int>(level);
      }
      if(key == "FLIGHT_CONTROL") result.flight_control = parse_flight_control(lower(value));
      if(key == "JOYSTICK_DEVICE") result.joystick_device = value;
      if(key == "ESCAPE_KEY") {
        auto const binding{lower(value)};
        if(binding != "menu" && binding != "eject") throw std::invalid_argument{"ESCAPE_KEY must be MENU or EJECT."};
        result.escape_ejects = binding == "eject";
      }
      if(key == "CD_MUSIC" || key == "AIRSPEED_THRUST") {
        auto const setting{lower(value)};
        if(setting != "on" && setting != "off" && setting != "1" && setting != "0") throw std::invalid_argument{std::string(key) + " must be ON or OFF."};
        bool const enabled{setting == "on" || setting == "1"};
        if(key == "CD_MUSIC") result.audio.cd_music = enabled;
        else result.airspeed_thrust = enabled;
      }
      for(unsigned int i{0}; i < names.size(); ++i) {
        if(key == names[i]) set_graphics_value(result, static_cast<graphics_field>(i), line.substr(equals + 1));
      }
    }
    if(end == text.npos) break;
    text.remove_prefix(end + 1);
  }
  return result;
}
graphics_settings load_graphics(std::filesystem::path const &directory) {
  auto const path{directory / graphics_filename};
  if(!std::filesystem::exists(path)) return {};
  std::ifstream input{path, std::ios::binary};
  if(!input) throw std::runtime_error{"Cannot read " + path.string()};
  std::array<char, 4097> buffer{};
  input.read(buffer.data(), buffer.size());
  if(input.bad()) throw std::runtime_error{"Cannot read " + path.string()};
  return parse_graphics({buffer.data(), static_cast<size_t>(input.gcount())});
}
void save_graphics(std::filesystem::path const &directory, graphics_settings const &settings) {
  std::ostringstream text;
  text << "# TFX Redux preferences. Command-line options override these at startup.\n";
  for(unsigned int i{0}; i < names.size(); ++i) {
    auto const field{static_cast<graphics_field>(i)};
    // Persist full precision; the compact value shown in the menu is only a label.
    auto const value{field == graphics_field::field_of_view ? std::format("{}", settings.video.field_of_view) : field == graphics_field::lod_scale ? std::format("{}", settings.video.lod_scale) : graphics_value(settings, field)};
    auto checked{settings};
    set_graphics_value(checked, field, value);
    text << names[i] << '=' << value << '\n';
  }
  if(settings.audio.engine) text << "MUSIC_ENGINE=" << music_engine_name(*settings.audio.engine) << '\n';
  text << "SOUND_VOLUME=" << settings.audio.sound_volume << '\n';
  text << "MUSIC_VOLUME=" << settings.audio.music_volume << '\n';
  if(settings.flight_control) text << "FLIGHT_CONTROL=" << control_names.at(static_cast<size_t>(*settings.flight_control)) << '\n';
  if(!settings.joystick_device.empty()) text << "JOYSTICK_DEVICE=" << settings.joystick_device << '\n';
  text << "ESCAPE_KEY=" << (settings.escape_ejects ? "EJECT" : "MENU") << '\n';
  if(settings.audio.cd_music) text << "CD_MUSIC=" << (*settings.audio.cd_music ? "ON" : "OFF") << '\n';
  text << "AIRSPEED_THRUST=" << (settings.airspeed_thrust ? "ON" : "OFF") << '\n';
  auto const destination{directory / graphics_filename};
  auto temporary{destination};
  temporary += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
  try {
    {
      std::ofstream output{temporary, std::ios::binary};
      output << text.str();
      output.close();
      if(!output) throw std::runtime_error{"Cannot save " + destination.string()};
    }
    std::filesystem::rename(temporary, destination);
  } catch(...) {
    std::error_code error;
    std::filesystem::remove(temporary, error);
    throw;
  }
}
} // namespace tfx::configuration
