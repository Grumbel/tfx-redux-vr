#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <iostream>
#include <map>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#include <boost/program_options.hpp>
#include "platform/audio_output.h"
#include "platform/flight.h"
#include "platform/joysticks.h"
#include "platform/window.h"
#include "platform/presentations.h"
#include "platform/recording.h"
#include "audio/runtime.h"
#include "audio/sc55_synth.h"
#include "configuration/graphics.h"
#include "resources/installation.h"
#include "world/environment.h"

namespace {

enum class qsound_mode {
  automatic,
  on,
  off
};

// Native LANG values 1..5 index the directory table at DATA:AB1C.
std::array<std::string_view, 5> constexpr language_names{"english", "french", "german", "italian", "spanish"};

unsigned int number(std::string_view const text) {
  unsigned int result{0};
  auto const [end, error]{std::from_chars(text.data(), text.data() + text.size(), result)};
  if(error != std::errc{} || end != text.data() + text.size()) throw std::runtime_error{"expected a non-negative integer: " + std::string{text}};
  return result;
}

} // anonymous namespace

auto main(int const argc, char const *const argv[])->int try {
  std::optional<std::filesystem::path> data_directory;
  std::optional<std::filesystem::path> rom_directory;
  std::optional<std::filesystem::path> cd_cue;
  std::optional<std::filesystem::path> cd_audio_directory;
  std::optional<tfx::configuration::music_engine> music_override;
  std::optional<bool> cd_music_override;
  std::optional<bool> airspeed_thrust_override;
  qsound_mode selected_qsound{qsound_mode::automatic};
  std::string mission_name{"miss501"};
  std::string override_environment;
  std::string override_grid;
  tfx::configuration::graphics_settings graphics;
  auto &video{graphics.video};
  auto &scale{graphics.window_scale};
  using tfx::configuration::graphics_field;
  std::map<std::string_view, graphics_field> const graphics_options{
    {"resolution", graphics_field::resolution}, {"scale", graphics_field::window_scale},
    {"fov", graphics_field::field_of_view}, {"draw-distance", graphics_field::draw_distance},
    {"lod-scale", graphics_field::lod_scale}, {"max-aircraft-dot-size", graphics_field::max_aircraft_dot_size},
    {"waypoint-chevron", graphics_field::waypoint_chevron},
  };
  std::vector<std::pair<graphics_field, std::string>> graphics_overrides;
  unsigned int scene_radius{6};
  unsigned int frame_limit{0};
  unsigned int flight_steps{0};
  unsigned int flight_frames{0};
  tfx::simulation::flight_model model{tfx::simulation::flight_model::arcade};
  bool inspect{false};
  bool direct_mission{false};
  bool skip_intro{false};
  bool model_selected{false};
  bool language_selected{false};
  bool career_rules{false};
  bool fullscreen{false};
  bool gpu_scene{false};
  std::optional<tfx::flight::control_source> control_override;
  std::optional<unsigned int> joystick;
  std::string presentation;
  std::string presentation_function;
  std::string language{"english"};
  std::optional<vec2<unsigned int>> override_cell;
  std::optional<std::filesystem::path> screenshot;
  std::optional<std::filesystem::path> replay;
#ifndef NDEBUG
  std::optional<std::filesystem::path> capture_recipe;
#endif // NDEBUG
  boost::program_options::options_description options{"Options", 110};
  options.add_options()
    ("help,h", "Show command-line help")
    ("data-dir", boost::program_options::value<std::string>()->value_name("DIRECTORY"), "Original TFX 2.05 installation (DID.DAT and TFX.DAT)")
    ("mission", boost::program_options::value<std::string>()->value_name("N"), "Enter a mission directly instead of the original front end")
    ("career-rules", "Use campaign firing permissions and finite stores with --mission")
    ("environment", boost::program_options::value<std::string>()->value_name("NAME"), "Override mission lighting and weather (e.g. somal_n)")
    ("presentation", boost::program_options::value<std::string>()->value_name("NAME[:FUNCTION]"), "Play a cinematic by name (e.g. cdintro)")
    ("replay", boost::program_options::value<std::string>()->value_name("FILE"), "Play a saved flight recording; --skip-intro omits the WNN prelude")
    ("skip-intro", "Start at pilot enrolment without the opening sequence")
    ("language", boost::program_options::value<std::string>()->value_name("NAME"), "english, french, german, italian or spanish")
    ("flight-model", boost::program_options::value<std::string>()->value_name("NAME"), "arcade, simple, military-spec or realistic; overrides TFX.CFG")
    ("enable-airspeed-thrust", "Vary engine thrust with Mach and altitude (default in Military-spec and Realistic)")
    ("disable-airspeed-thrust", "Use the original TFX thrust calculation for this session")
    ("control", boost::program_options::value<std::string>()->value_name("NAME"), "Use keyboard, mouse or joystick for this launch")
    ("joystick", boost::program_options::value<std::string>()->value_name("N"), "Use joystick slot 0..15 for steering (see --list-joysticks)")
    ("list-joysticks", "List connected controllers and their joystick slots")
    ("music", boost::program_options::value<std::string>()->value_name("NAME"), "Synth: none, soundblaster-fm, roland-lapc, roland-scc1a or roland-sc55")
    ("cd-music", "Use CD music during flight, independently of the selected synth")
    ("no-cd-music", "Use the selected synth during flight instead of CD music")
    ("cd-cue", boost::program_options::value<std::string>()->value_name("FILE"), "Play CD music from a CUE/BIN image (default: fetched disc)")
    ("cd-audio-dir", boost::program_options::value<std::string>()->value_name("DIR"), "Play numbered local FLAC, Ogg, MP3 or WAV CD tracks")
    ("qsound", boost::program_options::value<std::string>()->value_name("MODE"), "auto, on or off; reconstructed Sound Blaster spatial effects (default: auto)")
    ("rom-dir", boost::program_options::value<std::string>()->value_name("DIRECTORY"), "Override automatic audio-firmware lookup")
    ("resolution", boost::program_options::value<std::string>()->value_name("WxH"), "Fixed render size, or auto for actual window pixels")
    ("fov", boost::program_options::value<std::string>()->value_name("DEGREES"), "Horizontal field of view, 10..170 (original/default: 64.01)")
    ("draw-distance", boost::program_options::value<std::string>()->value_name("N"), "Terrain radius in cells (default: 16; original: 8); 0/infinite draws the whole map")
    ("lod-scale", boost::program_options::value<std::string>()->value_name("N"), "Visual LOD distance multiplier; default 0.1; 0 disables mesh cutoffs, 1 is original")
    ("waypoint-chevron", boost::program_options::value<std::string>()->value_name("on|off"), "Show the active waypoint on the HUD compass (default: on)")
    ("max-aircraft-dot-size", boost::program_options::value<std::string>()->value_name("PIXELS"), "Maximum diameter of distant aircraft dots in render pixels (default 5)")
    ("scale", boost::program_options::value<std::string>()->value_name("N"), "Initial window scale (320x200 or --resolution); 0 fits desktop")
    ("gpu-scene", "Experimental: draw the 3D scene with the GPU; F11 switches during flight")
    ("opengl-es", "Display through OpenGL ES 3.0 instead of OpenGL 3.3")
    ("vr", "Experimental: fly in an OpenXR headset (Linux with X11); F12 recentres")
    ("fullscreen", "Start fullscreen; Alt+Enter toggles at any time");
  boost::program_options::options_description allowed_options;
  allowed_options.add(options);
#ifndef NDEBUG
  boost::program_options::options_description developer_options{"Developer options", 110};
  developer_options.add_options()
    ("menu", boost::program_options::value<std::string>()->value_name("NAME"), "Run an original options menu")
    ("inspect", "Free scene camera: WASD, R/F, arrows/right-drag, Shift")
    ("flight-steps", boost::program_options::value<std::string>()->value_name("N"), "Advance N four-tick physics steps without intermediate drawing")
    ("flight-frames", boost::program_options::value<std::string>()->value_name("N"), "Advance N complete four-tick flight frames before capture")
    ("grid", boost::program_options::value<std::string>()->value_name("NAME"), "Inspect an alternate stored terrain grid")
    ("cell", boost::program_options::value<std::string>()->value_name("X,Z"), "Inspect a particular terrain cell")
    ("scene-radius", boost::program_options::value<std::string>()->value_name("N"), "Inspection neighbourhood in tiles (default 6)")
    ("capture-scene", boost::program_options::value<std::string>()->value_name("FILE"), "Stage a reproducible still (requires --mission and --screenshot)")
    ("screenshot", boost::program_options::value<std::string>()->value_name("FILE"), "Save the current scene as a PPM image without opening a window")
    ("frames", boost::program_options::value<std::string>()->value_name("N"), "Exit the window after N frames (0 is unlimited)");
  allowed_options.add(developer_options);
#endif // NDEBUG
  boost::program_options::positional_options_description const positional_options;
  auto parsed{boost::program_options::command_line_parser(argc, argv)
    .options(allowed_options)
    .positional(positional_options)
    .style(boost::program_options::command_line_style::unix_style & ~boost::program_options::command_line_style::allow_guessing)
    .run()};
  // Retain the final occurrence, in argument order, as the existing launcher does.
  // This also preserves ordered choices such as --joystick followed by --control.
  std::vector<boost::program_options::option> selected_options;
  for(auto const &option : parsed.options) {
    std::erase_if(selected_options, [&](auto const &previous){ return previous.string_key == option.string_key; });
    selected_options.push_back(option);
  }
  parsed.options = std::move(selected_options);
  boost::program_options::variables_map arguments;
  boost::program_options::store(parsed, arguments);
  boost::program_options::notify(arguments);
  if(arguments.contains("help")) {
    std::cout << "TFX Redux — enhanced native flight simulation\n"
                 "Usage: tfx [--data-dir DIRECTORY] [--mission 501] [--scale N]\n\n"
              << options;
    std::cout << "\nGraphics: flight menu > Graphics; saved in REDUX.CFG beside the game data.\n"
                 "Command-line graphics options override saved choices at startup.\n"
                 "\nGame files: current directory, then " << tfx::resources::default_game_directory().string() << "\n"
                 "ROMs: selected game directory, then the same default asset directory.\n"
                 "\nHold =/- for thrust. Arcade and Simple also use the mouse buttons for throttle.\n"
                 "Arcade uses mouse steering; other models use the original arrow-key controls.\n"
                 "Keypad * raises afterburner; Alt+keypad * or keypad - lowers it; / switches it off.\n"
                 "[ and ] toggle engines. G operates the gear, H the arrestor hook and W the wheel brakes.\n"
                 "B toggles the airbrake on the Eurofighter and carrier F-22.\n"
                 "Alt+B deploys the Eurofighter or F-117 brake chute. Shift+B cuts it away.\n"
                 "E/S toggle ECM/stealth on Eurofighter/F-22; Insert releases chaff; Delete releases a flare.\n"
                 "Enter selects air-to-air weapons; Backspace/O air-to-ground; F/Ctrl selects cannon/navigation.\n"
                 "C cycles radar/emitter targets; Z opens/locks laser designator; mouse/arrows aim; wheel or comma/period zoom.\n"
                 "X clears targets; F1 returns to flight view; Space fires; Alt+J jettisons ground stores/tanks; T toggles accelerated time; P/Pause pauses; Shift+Q opens quit/enrol confirmation.\n"
                 "Backtick opens the flight menu. By default Escape also opens it and Ctrl+Escape twice ejects.\n"
                 "Choose Esc Key > Eject (2x) to eject with two presses of Escape. After ejection, Escape finishes the mission.\n"
                 "M opens the tactical map; any key returns. D toggles external flight information; Shift+D restores default stores and countermeasures.\n"
                 "1/2/3 cycle the MFDs; R changes radar range; N selects the ground-target preview.\n"
                 "Shift+N toggles infrared night vision; Y/U adjust HUD brightness; apostrophe opens/closes the refuelling hookup.\n"
                 "I or backslash toggles ILS; Alt+L requests automatic landing.\n"
                 "A toggles autopilot; 7/8/9/0 choose waypoint/heading/track/speed hold; arrows adjust targets.\n"
                 "Ctrl+N selects the next waypoint and Ctrl+Shift+N selects the previous one.\n"
                 "5 toggles stick pressure; 6 selects cruise speed; Tab toggles recovery.\n"
                 "Page Up/Down or keypad 9/3 raise and lower the cockpit.\n"
                 "Right Shift+arrows turn the view; +Home/End change distance; +Page Up/Down roll supported views.\n"
                 "Ctrl+arrows/Page Up/Down move the chase camera. Keypad navigation keys also work.\n"
                 "4 saves a numbered GRAB_00.LBM screenshot in the game directory.\n"
                 "Alt+V starts/stops recording; choose its filename in configuration. WNN replay follows mission completion.\n"
                 "F1 cockpit; Shift+F1 full forward; F2/F3 look left/right; F4 rear; F5 chase.\n"
                 "Click either button during cockpit mouselook to look straight ahead.\n"
                 "Move the mouse to orbit external views and scroll to zoom. Select the view again to reset it,\n"
                 "or click either button in Military Spec or Realistic, or while paused in any flight model.\n"
                 "F6 fly-past; F7 tactical; F8 fired-store camera (twice: nose view).\n"
                 "F9 target observer; F10 virtual cockpit/target tracking.\n";
#ifndef NDEBUG
    std::cout << '\n' << developer_options;
#endif // NDEBUG
    return EXIT_SUCCESS;
  }
  for(auto const &option : parsed.options) {
    auto const &key{option.string_key};
    auto const value{[&]() -> std::string const& { return arguments.at(key).as<std::string>(); }};
    if(key == "data-dir") {
      data_directory = value();
    } else if(key == "rom-dir") {
      rom_directory = value();
    } else if(key == "qsound") {
      auto const selected{value()};
      if(selected == "auto") {
        selected_qsound = qsound_mode::automatic;
      } else if(selected == "on") {
        selected_qsound = qsound_mode::on;
      } else if(selected == "off") {
        selected_qsound = qsound_mode::off;
      } else {
        throw std::runtime_error{"qsound must be auto, on or off"};
      }
    } else if(key == "cd-cue") {
      cd_cue = value();
    } else if(key == "cd-audio-dir") {
      cd_audio_directory = value();
    } else if(key == "music") {
      auto const selected{value()};
      if(selected == "soundblaster-cd" || selected == "cd") {
        music_override = tfx::configuration::music_engine::fm;
        cd_music_override = true;
      } else {
        music_override = tfx::configuration::parse_music_engine(selected);
      }
    } else if(key == "cd-music") {
      cd_music_override = true;
    } else if(key == "no-cd-music") {
      cd_music_override = false;
    } else if(key == "enable-airspeed-thrust" || key == "disable-airspeed-thrust") {
      airspeed_thrust_override = key == "enable-airspeed-thrust";
    } else if(key == "language") {
      language = value();
      language_selected = true;
      if(std::ranges::find(language_names, language) == language_names.end()) throw std::runtime_error{"unknown TFX language: " + language};
    } else if(key == "replay") {
      replay = value();
    } else if(key == "skip-intro") {
      skip_intro = true;
    } else if(key == "gpu-scene") {
      gpu_scene = true;
    } else if(key == "opengl-es") {
      tfx::platform::require_opengl_es();
    } else if(key == "vr") {
      tfx::platform::require_headset();
    } else if(key == "fullscreen") {
      fullscreen = true;
    } else if(key == "mission") {
      direct_mission = true;
      auto const selected{value()};
      mission_name = "miss" + std::to_string(number(selected));
    } else if(key == "career-rules") {
      career_rules = true;
    } else if(key == "environment") {
      override_environment = value();
    } else if(key == "presentation") {
      auto const &selection{value()};
      auto const colon{selection.find(':')};
      presentation = selection.substr(0, colon);
      if(colon != std::string::npos) presentation_function = selection.substr(colon + 1);
    } else if(key == "joystick") {
      joystick = number(value());
      if(*joystick > GLFW_JOYSTICK_LAST) throw std::runtime_error{"joystick index must be between 0 and 15"};
      control_override = tfx::flight::control_source::joystick;
    } else if(key == "control") {
      control_override = tfx::configuration::parse_flight_control(value());
    } else if(key == "flight-model") {
      model_selected = true;
      auto const selected{value()};
      if(selected == "arcade") {
        model = tfx::simulation::flight_model::arcade;
      } else if(selected == "simple") {
        model = tfx::simulation::flight_model::simple;
      } else if(selected == "military-spec") {
        model = tfx::simulation::flight_model::military_spec;
      } else if(selected == "realistic") {
        model = tfx::simulation::flight_model::realistic;
      } else {
        throw std::runtime_error{"flight model must be arcade, simple, military-spec or realistic"};
      }
    } else if(auto const found{graphics_options.find(key)}; found != graphics_options.end()) {
      auto const field{found->second};
      auto const text{value()};
      tfx::configuration::set_graphics_value(graphics, field, text);
      graphics_overrides.emplace_back(field, text);
    }
#ifndef NDEBUG
    else if(key == "menu") {
      presentation = "menu:" + value();
    } else if(key == "capture-scene") {
      capture_recipe = value();
    } else if(key == "inspect") {
      inspect = true;
    } else if(key == "flight-steps") {
      flight_steps = number(value());
    } else if(key == "flight-frames") {
      flight_frames = number(value());
    } else if(key == "grid") {
      override_grid = value();
    } else if(key == "cell") {
      auto const &cell{value()};
      auto const comma{cell.find(',')};
      if(comma == std::string::npos) throw std::runtime_error{"--cell expects X,Z"};
      inspect = true;
      override_cell = vec2<unsigned int>{number(cell.substr(0, comma)), number(cell.substr(comma + 1))};
      if(override_cell->x >= tfx::world::map_width || override_cell->y >= tfx::world::map_height) throw std::runtime_error{"cell must lie within 0..199 on each axis"};
    } else if(key == "scene-radius") {
      scene_radius = number(value());
      if(scene_radius < 1 || scene_radius > 20) throw std::runtime_error{"scene radius must be between 1 and 20 tiles"};
    } else if(key == "screenshot") {
      screenshot = value();
    } else if(key == "frames") {
      frame_limit = number(value());
    }
#endif // NDEBUG

  }
#ifndef NDEBUG
  if(capture_recipe && (!direct_mission || !screenshot || inspect || flight_steps || flight_frames || !presentation.empty() || replay)) {
    throw std::runtime_error{"--capture-scene requires --mission and --screenshot; cannot combine with inspection, presentations, replay or flight stepping"};
  }
#endif // NDEBUG
  if(arguments.contains("list-joysticks")) {
    tfx::platform::glfw_runtime runtime;
    auto const devices{tfx::platform::connected_joysticks()};
    auto const *automatic{tfx::flight::select_joystick(devices, {}, {})};
    if(devices.empty()) std::cout << "No joysticks detected.\n";
    for(auto const &device : devices) {
      std::cout << device.slot << ": " << device.name << " (" << device.axes << " axes, " << device.buttons << " buttons)"
                << (device.gamepad ? " [gamepad]" : "")
                << (&device == automatic ? " [automatic steering]" : "") << '\n';
    }
    return EXIT_SUCCESS;
  }
  if(cd_cue && cd_audio_directory) throw std::runtime_error{"choose either --cd-cue or --cd-audio-dir"};
  if(career_rules && !direct_mission) throw std::runtime_error{"--career-rules requires --mission"};
  auto const archive_path{tfx::resources::select_game_archive(data_directory, cd_cue)};
  try {
    graphics = tfx::configuration::load_graphics(archive_path.parent_path());
  }
  catch(std::exception const &error) {
    std::cerr << "Redux preferences unavailable: " << error.what() << "; using defaults.\n";
    graphics = {};
  }
  for(auto const &[field, value] : graphics_overrides) tfx::configuration::set_graphics_value(graphics, field, value);
  graphics.airspeed_thrust_override = airspeed_thrust_override;
  graphics.joystick_slot_override = joystick;
  auto preferences{tfx::configuration::load(archive_path.parent_path())};
  if(model_selected) preferences.model = model;
  if(music_override) graphics.audio.engine = *music_override;
  if(cd_cue || cd_audio_directory) graphics.audio.cd_music = true;
  if(cd_music_override) graphics.audio.cd_music = *cd_music_override;
  auto const audio_settings{tfx::configuration::resolve_audio(preferences.music, graphics.audio)};
  auto const music_mode{audio_settings.engine == tfx::configuration::music_engine::none ? tfx::audio::music_mode::none
    : audio_settings.engine == tfx::configuration::music_engine::lapc ? tfx::audio::music_mode::lapc
    : audio_settings.engine == tfx::configuration::music_engine::fm ? tfx::audio::music_mode::fm
    : tfx::audio::music_mode::sound_canvas};
  auto const canvas_model{audio_settings.engine == tfx::configuration::music_engine::sc55 ? tfx::audio::sound_canvas_model::sc55 : tfx::audio::sound_canvas_model::scc1a};
  preferences.preferred_control = control_override.value_or(graphics.flight_control.value_or(preferences.preferred_control));
  preferences.control = preferences.model == tfx::simulation::flight_model::arcade ? tfx::flight::control_source::mouse : preferences.preferred_control;
  if(control_override == tfx::flight::control_source::joystick && preferences.model == tfx::simulation::flight_model::arcade) throw std::runtime_error{"joystick steering requires Simple, Military-spec or Realistic flight; Arcade uses relative mouse input"};
  if(control_override == tfx::flight::control_source::mouse && preferences.model == tfx::simulation::flight_model::simple) throw std::runtime_error{"the original Simple model has no mouse steering; choose keyboard or joystick"};
  if(!language_selected && preferences.language >= 1 && preferences.language <= language_names.size()) language = language_names[preferences.language - 1];
  tfx::resources::archive const game{archive_path};
  tfx::resources::executable_tables const tables{archive_path.parent_path() / "TFX.DAT"};
  std::unique_ptr<tfx::audio::runtime> sound;
  std::unique_ptr<tfx::platform::audio_output> output;
  if(!screenshot && !inspect && !replay) {
    std::unique_ptr<tfx::audio::cd_player> cd;
    { // Keep an available CD source ready for the independent runtime switch.
      if(cd_cue || cd_audio_directory) {
        cd = std::make_unique<tfx::audio::cd_player>(cd_cue ? *cd_cue : *cd_audio_directory, tfx::platform::audio_output::sample_rate);
      } else {
        for(auto const &directory : {archive_path.parent_path(), tfx::resources::default_game_directory()}) {
          auto const cue{directory / "cd" / "tfx.cue"};
          if(std::filesystem::is_regular_file(cue)) {
            try {
              cd = std::make_unique<tfx::audio::cd_player>(cue, tfx::platform::audio_output::sample_rate);
            }
            catch(std::exception const &error) {
              if(audio_settings.cd_music) std::cerr << "CD image unavailable: " << error.what() << "; rerun scripts/fetch-assets to repair the disc.\n";
            }
            break;
          }
        }
      }
    }
    std::unique_ptr<tfx::audio::music_player> music;
    if(music_mode != tfx::audio::music_mode::none) {
      try {
        auto const launcher{tfx::resources::read_file(archive_path.parent_path() / "START.EXE")};
        if(music_mode == tfx::audio::music_mode::lapc || music_mode == tfx::audio::music_mode::sound_canvas) {
          std::string failure;
          for(auto const &directory : tfx::resources::rom_directories(archive_path.parent_path(), rom_directory)) {
            try {
              if(music_mode == tfx::audio::music_mode::lapc) {
                music = std::make_unique<tfx::audio::music_player>(game, launcher, directory, tfx::platform::audio_output::sample_rate);
              } else {
                music = std::make_unique<tfx::audio::music_player>(game, launcher,
                  tfx::audio::make_scc_music_device(launcher, std::make_unique<tfx::audio::sc55_synth>(directory, tfx::platform::audio_output::sample_rate, canvas_model)), tfx::platform::audio_output::sample_rate);
              }
              break;
            } catch(std::exception const &error) {
              failure = error.what();
            }
          }
          if(!music) throw std::runtime_error{failure};
        } else {
          music = std::make_unique<tfx::audio::music_player>(game, launcher,
            tfx::audio::make_fm_music_device(launcher, tfx::platform::audio_output::sample_rate), tfx::platform::audio_output::sample_rate);
        }
      } catch(std::exception const &error) {
        std::cerr << "Music unavailable: " << error.what();
        if(music_mode == tfx::audio::music_mode::lapc || music_mode == tfx::audio::music_mode::sound_canvas) std::cerr << "; run "
#ifdef _WIN32
          "scripts\\fetch-assets.bat"
#else
          "scripts/fetch-assets.sh"
#endif // _WIN32
          " to fetch the required Roland ROMs";
        std::cerr << ".\n";
      }
    }
    if(music) music->configure(music_mode, preferences.sound_effects, tables.music_orders);
    std::optional<tfx::audio::gus_parameters> gravis;
    auto effects_device{static_cast<tfx::audio::sound_device>(preferences.sound_effects)};
    if(preferences.sound_effects == 4) {
      try {
        gravis = tfx::audio::load_gus_parameters(tfx::resources::read_file(archive_path.parent_path() / "GUS.COM"));
      }
      catch(std::exception const &error) {
        std::cerr << "Gravis effects unavailable: " << error.what() << '\n';
        effects_device = tfx::audio::sound_device::none;
      }
    }
    std::unique_ptr<tfx::audio::qsound_effect> spatial;
    bool const sound_blaster{effects_device == tfx::audio::sound_device::sound_blaster || effects_device == tfx::audio::sound_device::sound_blaster16};
    if(selected_qsound == qsound_mode::on && !sound_blaster) throw std::runtime_error{"QSound requires Sound Blaster sound effects (SOUNDFX=1 or 3)"};
    if(sound_blaster && selected_qsound != qsound_mode::off) {
      spatial = std::make_unique<tfx::audio::qsound_effect>(tfx::platform::audio_output::sample_rate);
      std::cout << "QSound: built-in 8 kHz model, endpoint-clamped positions.\n";
    }
    if(preferences.sound_effects || music || cd) {
      try {
        sound = std::make_unique<tfx::audio::runtime>(tables.samples, game, tfx::platform::audio_output::sample_rate, effects_device, std::move(music), gravis, std::move(cd), music_mode, audio_settings.engine != tfx::configuration::music_engine::none || audio_settings.cd_music, std::move(spatial), audio_settings.cd_music);
        sound->set_volumes(graphics.audio.sound_volume, graphics.audio.music_volume);
        output = std::make_unique<tfx::platform::audio_output>([](void *const user, std::span<float> const pcm) noexcept {
          static_cast<tfx::audio::runtime*>(user)->render(pcm);
        }, sound.get());
      } catch(std::exception const &error) {
        std::cerr << "Sound output unavailable: " << error.what() << '\n';
        sound.reset();
      }
    }
  }
  if(!presentation.empty()) {
    tfx::platform::play_presentation(game, tables, presentation, presentation_function, language, scale, frame_limit, screenshot, sound.get(), fullscreen);
    return EXIT_SUCCESS;
  }
  tfx::world::flak_state flak_state;
  tfx::world::sky_state sky_state;
  tfx::world::animation_clock scenery_clock;
  tfx::sensors::air_lock seeker;
  vec2<int16_t> projection_origin{tfx::render::centre_x - 1, tfx::render::centre_y - 1};
  tfx::render::horizon_phase ground_phase;
  vec3<int32_t> ground_reference{0, 0, 0};
  tfx::actors::air_contact player_contact{
    .position{0, 0, 0},
    .angles{0, 0, 0},
    .speed{0},
  };
  tfx::render::precipitation rain;
  tfx::math::random_state session_random;
  int16_t nearby_hostile_count{0};
  int16_t last_released_mount{0};
  bool flight_information{true};
  bool cannon_navigation{true};
  tfx::cockpit::tactical_map_animation map_animation;
  tfx::flight::cheat_code cheat;
  tfx::missions::inherited_setup mission_state;
  auto recording_name{tables.configuration_widgets().recording_name};
  tfx::weapons::pylon_inventory launch_inventory;
  launch_inventory.back() = {
    .weapon{std::to_underlying(tfx::weapons::weapon_id::cannon)},
  };
  tfx::platform::flight_options const flight{
    .mission{mission_name},
    .data_directory{archive_path.parent_path()},
    .environment{override_environment},
    .grid{override_grid},
    .cell{override_cell ? std::optional<vec2<unsigned int>>{std::in_place, *override_cell} : std::nullopt},
    .screenshot{screenshot},
    .scale{scale},
    .scene_radius{scene_radius},
    .frame_limit{frame_limit},
    .flight_steps{flight_steps},
    .flight_frames{flight_frames},
    .fullscreen{fullscreen},
    .preferences{preferences},
    .flak{flak_state},
    .sky{sky_state},
    .scenery_clock{scenery_clock},
    .seeker{seeker},
    .projection_origin{projection_origin},
    .ground_phase{ground_phase},
    .ground_reference{ground_reference},
    .player_contact{player_contact},
    .nearby_hostile_count{nearby_hostile_count},
    .last_released_mount{last_released_mount},
    .flight_information{flight_information},
    .cannon_navigation{cannon_navigation},
    .map_animation{map_animation},
    .cheat{cheat},
    .mission_state{mission_state},
    .recording_name{recording_name},
    .launch_inventory{launch_inventory},
    .rain{rain},
    .session_random{session_random},
    .sound{sound.get()},
    .inspect{inspect},
    .gpu_scene{gpu_scene},
    .video{video},
    .graphics{&graphics},
#ifndef NDEBUG
    .capture_recipe{capture_recipe},
#endif
  };
  if(replay) {
    tfx::world::mission const selected{game, mission_name};
    tfx::world::environment const environment{game, selected.grid_name(), selected.environment};
    tfx::world::assets assets{game};
    tfx::world::scene scene{environment, assets};
    tfx::render::software_renderer renderer{tables};
    tfx::platform::window window{scale, video.resolution, video.automatic_resolution, fullscreen};
    tfx::render::dac_palette infrared{};
    auto const colours{game.read("colours/" + environment.lighting.infrared_palette_name + ".col")};
    std::ranges::copy(colours, infrared.begin());
    tfx::platform::replay_recording(window, game, tables, scene, renderer, *replay, 0, 0, infrared, !skip_intro);
  } else if(direct_mission || inspect || flight_steps || flight_frames || !override_environment.empty() || !override_grid.empty()) {
    auto const mission_digits{std::string_view{mission_name}.substr(std::string_view{"miss"}.size())};
    tfx::missions::variables campaign{
      {"mission", static_cast<int32_t>(number(mission_digits))},
      {"arcade", career_rules ? 0 : 1},
    };
    tfx::platform::fly_mission(game, tables, flight, campaign);
  } else {
    tfx::platform::play_game(game, tables, archive_path.parent_path(), language, skip_intro, flight);
  }
  return EXIT_SUCCESS;
} catch(boost::program_options::error const &error) {
  std::cerr << "ERROR: " << error.what() << "; use --help\n";
  return EXIT_FAILURE;
} catch(std::exception const &error) {
  std::cerr << "ERROR: " << error.what() << std::endl;
  return EXIT_FAILURE;
}
