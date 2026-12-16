#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include "configuration/graphics.h"
#include "presentation/configuration_menu.h"
#include "presentation/graphics_menu.h"

void require(bool ok, char const *message) {
  if(!ok) throw std::runtime_error{message};
}
int main() try {
  using tfx::configuration::graphics_field;
  using tfx::configuration::graphics_filename;
  using tfx::configuration::graphics_settings;
  using tfx::configuration::load_graphics;
  using tfx::configuration::parse_graphics;
  using tfx::configuration::save_graphics;
  using tfx::configuration::set_graphics_value;
  using tfx::presentation::graphics_action;
  using tfx::presentation::graphics_key;
  using tfx::presentation::graphics_menu;
  using tfx::presentation::widget_font;
  graphics_settings state;
  auto const unchanged{state};
  for(auto const &[field, text] : std::initializer_list<std::pair<graphics_field, std::string_view>>{
    {graphics_field::resolution, "0x600"}, {graphics_field::resolution, "16385x200"},
    {graphics_field::resolution, "10000x10000"}, {graphics_field::resolution, "640x400junk"},
    {graphics_field::field_of_view, "nan"}, {graphics_field::field_of_view, "9"}, {graphics_field::field_of_view, "171"},
    {graphics_field::draw_distance, "-1"}, {graphics_field::draw_distance, "10001"},
    {graphics_field::lod_scale, "-0.1"}, {graphics_field::lod_scale, "inf"}, {graphics_field::window_scale, "17"},
    {graphics_field::max_aircraft_dot_size, "0"}, {graphics_field::max_aircraft_dot_size, "2.5"},
    {graphics_field::max_aircraft_dot_size, "-1"}, {graphics_field::max_aircraft_dot_size, "4294967296"},
    {graphics_field::waypoint_chevron, "sideways"}}) {
    bool refused{false};
    try {
      set_graphics_value(state, field, text);
    } catch(std::invalid_argument const &) {
      refused = true;
    }
    require(refused, "invalid graphics value accepted");
    require(state.video.max_aircraft_dot_size == unchanged.video.max_aircraft_dot_size, "rejected edit changed the aircraft dot cap");
    require(state.video.resolution == unchanged.video.resolution && state.video.field_of_view == unchanged.video.field_of_view && state.video.lod_scale == unchanged.video.lod_scale && state.video.draw_distance == unchanged.video.draw_distance && state.window_scale == unchanged.window_scale, "rejected edit mutated settings");
  }
  state = parse_graphics("# test\r\nRESOLUTION=1001x603\r\nFOV=97.25\nDRAW_DISTANCE=INFINITE\nLOD_SCALE=0\nWINDOW_SCALE=2\nUNKNOWN=kept out\n");
  require(state.video.max_aircraft_dot_size == 5 && unchanged.video.max_aircraft_dot_size == 5, "new and existing installs must default to a five-pixel aircraft dot cap");
  state.video.max_aircraft_dot_size = parse_graphics("MAX_AIRCRAFT_DOT_SIZE=7\n").video.max_aircraft_dot_size;
  require(state.video.max_aircraft_dot_size == 7, "saved aircraft dot cap was ignored");
  require(state.video.waypoint_chevron && unchanged.video.waypoint_chevron, "waypoint chevron must default on for existing and new installations");
  state.video.waypoint_chevron = parse_graphics("WAYPOINT_CHEVRON=off\r\n").video.waypoint_chevron;
  require(!state.video.waypoint_chevron, "saved waypoint chevron setting was ignored");
  require(!state.flight_control, "old Redux preferences overrode the installation's controller");
  require(!state.escape_ejects && !unchanged.escape_ejects, "Escape must open the menu on existing and new installations");
  state.escape_ejects = parse_graphics("ESCAPE_KEY=eject\r\n").escape_ejects;
  require(state.escape_ejects, "original Escape binding was not read");
  require(!state.audio.engine && !state.audio.cd_music, "old Redux graphics configuration changed music selection");
  require(state.audio.sound_volume == 100 && state.audio.music_volume == 100, "old preferences changed playback levels");
  require(state.airspeed_thrust_enabled(), "existing installations must start with airspeed thrust");
  require(!parse_graphics("AIRSPEED_THRUST=off\r\n").airspeed_thrust_enabled() && parse_graphics("AIRSPEED_THRUST=1\n").airspeed_thrust_enabled(), "airspeed thrust switch parsing");
  state.airspeed_thrust = false;
  state.airspeed_thrust_override = true;
  state.audio.engine = tfx::configuration::music_engine::sc55;
  state.audio.cd_music = true;
  require(!state.video.automatic_resolution && state.video.resolution == vec2<int>{1001, 603} && state.video.field_of_view == 97.25 && state.video.draw_distance == 0 && state.video.lod_scale == 0 && state.window_scale == 2, "saved graphics parsing changed values");
  // The editor logic needs no artwork. An empty synthetic font keeps this
  // cancellation/validation test independent of the original game assets.
  tfx::resources::bytes font_bytes(0x100000, 0);
  widget_font font{font_bytes};
  graphics_menu menu{font, state};
  auto const edit{[](graphics_menu &menu, int row, std::string_view text){
    menu.click({180, static_cast<int16_t>(60 + 16 * row)});
    for(unsigned char c : text) menu.character(c);
  }};
  edit(menu, 2, "999");
  menu.click({260, 172});
  require(menu.result() == graphics_action::none && menu.value().video.field_of_view == 97.25, "invalid edit applied");
  menu.click({160, 172});
  require(menu.result() == graphics_action::cancel, "invalid edit prevented cancellation");
  graphics_menu apply{font, state};
  edit(apply, 2, "105.5");
  edit(apply, 0, "AUTO");
  edit(apply, 1, "FIT");
  edit(apply, 5, "3");
  apply.click({180, 156});
  require(apply.value().video.waypoint_chevron && !state.video.waypoint_chevron, "clicking the waypoint toggle changed the live setting before Apply");
  apply.click({260, 172});
  require(apply.value().video.max_aircraft_dot_size == 3 && state.video.max_aircraft_dot_size == 7, "editing the aircraft dot cap did not preserve the pending choice");
  require(apply.result() == graphics_action::apply && apply.value().video.field_of_view == 105.5 && apply.value().video.automatic_resolution && apply.value().window_scale == 0 && apply.window_resize_requested(), "arbitrary values/auto/fit did not apply");
  require(state.video.field_of_view == 97.25, "menu changed its input before Apply");
  graphics_menu precision{font, graphics_settings{}};
  precision.click({180, 92});
  precision.press(graphics_key::enter);
  precision.click({260, 172});
  require(precision.value().video.field_of_view == graphics_settings{}.video.field_of_view, "opening and accepting FOV rounded its value");
  require(!precision.window_resize_requested(), "editing FOV resized the window");
  graphics_menu defaults{font, state};
  defaults.click({70, 172});
  defaults.click({260, 172});
  auto const &fresh{defaults.value()};
  require(fresh.video.waypoint_chevron, "Defaults did not restore the waypoint chevron");
  require(fresh.video.max_aircraft_dot_size == 5, "Defaults did not restore the aircraft dot cap");
  require(fresh.video.automatic_resolution && fresh.video.draw_distance == 16 && fresh.video.lod_scale == .1 && fresh.video.field_of_view == graphics_settings{}.video.field_of_view && fresh.window_scale == 0, "Defaults did not restore all graphics choices");
  require(fresh.audio.engine == state.audio.engine && fresh.audio.cd_music == state.audio.cd_music, "graphics Defaults changed audio choices");
  require(fresh.escape_ejects, "graphics Defaults changed the Escape binding");
  require(!fresh.airspeed_thrust && fresh.airspeed_thrust_enabled(), "graphics Defaults changed the saved or overridden flight model");
  graphics_menu limits{font, state};
  limits.click({276, 108});
  require(limits.value().video.draw_distance == 0, "infinite distance wrapped incorrectly");
  limits.click({132, 108});
  require(limits.value().video.draw_distance == 10000, "cannot step back from infinite distance");
  limits.click({132, 124});
  require(limits.value().video.lod_scale == 0, "LOD went negative");
  limits.press(graphics_key::down);
  limits.press(graphics_key::left);
  require(limits.value().video.max_aircraft_dot_size == 6, "keyboard did not reach the aircraft dot setting");
  edit(limits, 5, "1");
  limits.click({132, 140});
  require(limits.value().video.max_aircraft_dot_size == 1, "aircraft dot cap dropped below one pixel");
  limits.click({276, 140});
  require(limits.value().video.max_aircraft_dot_size == 2, "aircraft dot arrow did not step by one pixel");
  auto const root{std::filesystem::temp_directory_path() / ("tfx-graphics-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))};
  std::filesystem::create_directory(root);
  struct cleanup {
    std::filesystem::path path;
    ~cleanup() {
      std::error_code error;
      std::filesystem::remove_all(path, error);
    }
  } const cleanup{root};
  require(load_graphics(root).video.draw_distance == 16, "missing file did not use defaults");
  {
    std::ofstream original{root / "TFX.CFG"};
    original << "REALISM=0,1,1,1,0,1,1\n";
  }
  state.video.field_of_view = graphics_settings{}.video.field_of_view;
  save_graphics(root, state);
  auto loaded{load_graphics(root)};
  require(!loaded.video.waypoint_chevron, "the waypoint chevron came back on after restarting");
  require(loaded.video.max_aircraft_dot_size == 7, "aircraft dot cap did not survive a restart");
  require(loaded.video.field_of_view == state.video.field_of_view && loaded.video.resolution == state.video.resolution && loaded.window_scale == state.window_scale && loaded.video.draw_distance == 0, "saved choices lost precision or values");
  require(loaded.audio.engine == state.audio.engine && loaded.audio.cd_music == true, "graphics save lost independent CD/synth choices");
  require(loaded.escape_ejects, "saved Escape binding did not survive a restart");
  require(!loaded.airspeed_thrust_enabled() && !loaded.airspeed_thrust_override, "a graphics save persisted the command-line thrust override");
  tfx::configuration::settings preferences;
  tfx::presentation::configuration_menu_assets assets{font_bytes};
  std::string recording;
  for(bool const ejected : {false, true}) {
    tfx::presentation::configuration_menu menu{preferences, assets, font, recording, nullptr, &state, ejected};
    auto const buttons{menu.widgets()};
    auto const action{std::ranges::find(buttons, tfx::presentation::configuration_item::eject, &tfx::presentation::configuration_button::item)};
    require(action != buttons.end() && action->enabled && action->drawing.text == (ejected ? "END MISSION" : "EJECT"), "flight menu offers the wrong action for the pilot");
  }
  tfx::presentation::configuration_menu flight_menu{preferences, assets, font, recording, nullptr, &state};
  flight_menu.click({34, 33});
  require(flight_menu.page() == tfx::presentation::configuration_page::volume, "volume button missed its page");
  flight_menu.click({168, 78});
  require(state.audio.sound_volume == 50 && state.audio.music_volume == 100, "sound slider moved both levels");
  flight_menu.drag_volume({8, 102});
  require(state.audio.sound_volume == 0 && state.audio.music_volume == 100, "drag switched sliders when leaving the row");
  flight_menu.click({168, 102});
  flight_menu.press(0x4d);
  flight_menu.press(0x1c);
  require(state.audio.music_volume == 55 && flight_menu.page() == tfx::presentation::configuration_page::main, "keyboard volume change or return failed");
  flight_menu.click({212, 76});  // Esc Key: Menu
  require(!state.escape_ejects, "the Menu binding was not applied");
  flight_menu.click({244, 76});  // Esc Key: Eject (2x)
  require(state.escape_ejects, "the Eject binding was not applied");
  using tfx::flight::control_source;
  flight_menu.click({227, 108}); // Military-spec
  flight_menu.click({99, 60});   // Joystick
  require(preferences.control == control_source::joystick && state.flight_control == control_source::joystick, "Joystick selection was not remembered");
  flight_menu.click({99, 108});  // Arcade
  flight_menu.click({147, 60});  // Mouse
  require(preferences.control == control_source::mouse && state.flight_control == control_source::joystick, "Arcade replaced the chosen controller");
  flight_menu.click({227, 108});
  require(preferences.control == control_source::joystick, "leaving Arcade lost the joystick");
  flight_menu.click({202, 171});
  require(flight_menu.page() == tfx::presentation::configuration_page::realism, "could not reach the Realism menu");
  flight_menu.click({99, 155});
  require(!state.airspeed_thrust_enabled() && !state.airspeed_thrust_override, "Realism off did not take over from the launch flag");
  flight_menu.click({123, 155});
  require(state.airspeed_thrust_enabled(), "Realism on did not apply");
  state.video.automatic_resolution = true;
  state.video.lod_scale = .05;
  state.audio.cd_music = false;
  save_graphics(root, state);
  loaded = load_graphics(root);
  require(loaded.video.automatic_resolution && loaded.video.lod_scale == .05, "replacement save failed");
  require(loaded.audio.engine == tfx::configuration::music_engine::sc55 && loaded.audio.cd_music == false, "CD off was not preserved independently of the selected synth");
  require(loaded.airspeed_thrust_enabled(), "Realism selection did not survive a restart");
  require(loaded.audio.sound_volume == 0 && loaded.audio.music_volume == 55, "volume settings did not survive a restart");
  require(loaded.flight_control == control_source::joystick, "Joystick selection did not survive a restart");
  flight_menu.click({202, 171}); // Back to the main flight menu
  flight_menu.click({179, 60});  // Keyboard
  flight_menu.click({212, 76});  // Esc Key: Menu
  save_graphics(root, state);
  require(!load_graphics(root).escape_ejects, "switching back to Menu did not replace the saved Escape binding");
  require(load_graphics(root).flight_control == control_source::keyboard, "switching back to Keyboard did not replace the saved joystick");
  using tfx::flight::classify_joystick;
  using tfx::flight::joystick_device;
  std::array<joystick_device, 2> const devices{{
    {0, "X56 Throttle", "throttle/0", 8, 32, classify_joystick("X56 Throttle")},
    {1, "X56 Stick", "stick/0", 5, 16, classify_joystick("X56 Stick")}
  }};
  flight_menu.set_joysticks(devices);
  state.joystick_slot_override = 0;
  flight_menu.click({243, 60});  // Device...
  require(flight_menu.page() == tfx::presentation::configuration_page::joysticks, "could not reach the device picker");
  flight_menu.click({70, 68});   // Stick in the second row
  require(state.joystick_device == "stick/0" && !state.joystick_slot_override && preferences.control == control_source::joystick, "choosing the stick did not enable it and clear the slot override");
  state.joystick_slot_override = 0;
  save_graphics(root, state);
  loaded = load_graphics(root);
  require(loaded.joystick_device == "stick/0" && !loaded.joystick_slot_override && loaded.flight_control == control_source::joystick, "saving a device must retain its identity and discard the temporary USB slot");
  flight_menu.set_joysticks({});
  require(flight_menu.widgets().size() == 2 && state.joystick_device == "stick/0", "unplugging the chosen stick left stale device buttons or lost the choice");
  flight_menu.click({35, 35});   // Automatic
  flight_menu.press(0x01);
  save_graphics(root, state);
  require(flight_menu.page() == tfx::presentation::configuration_page::main && load_graphics(root).joystick_device.empty() && !state.joystick_slot_override, "switching back to automatic did not clear the device selection");
  std::ifstream original{root / "TFX.CFG"};
  std::string line;
  std::getline(original, line);
  require(line == "REALISM=0,1,1,1,0,1,1", "Redux graphics changed original configuration");
  for(auto const &entry : std::filesystem::directory_iterator(root)) require(entry.path().filename() == "TFX.CFG" || entry.path().filename() == graphics_filename, "temporary save file leaked");
  std::cout << "Graphics validation, menu Apply/Cancel/Defaults, arbitrary values, exact persistence and separate configuration passed\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}
