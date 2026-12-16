#include "configuration.h"
#include <iostream>
#include "platform/keyboard.h"
#include "platform/joysticks.h"
#include "configuration/save.h"
#include "presentation/graphics_menu.h"

namespace tfx::platform {
namespace {
bool configure_graphics(window &window, resources::executable_tables const &tables,
    configuration::graphics_settings &settings, std::filesystem::path const &directory,
    render::framebuffer const &background, render::palette const &palette) {
  presentation::graphics_menu menu{tables.interface_font(), settings};
  auto *const host{window.get()};
  auto *const previous_input{glfwGetWindowUserPointer(host)};
  glfwSetWindowUserPointer(host, &menu);
  auto const previous_key{window.set_key_callback([](GLFWwindow *host, int key, int, int action, int mods){
    if(action != GLFW_PRESS && action != GLFW_REPEAT) return;
    using presentation::graphics_key;
    std::optional<graphics_key> selected;
    switch(key) {
    case GLFW_KEY_ENTER:
    case GLFW_KEY_KP_ENTER:
      selected = graphics_key::enter;
      break;
    case GLFW_KEY_ESCAPE:
      selected = graphics_key::escape;
      break;
    case GLFW_KEY_BACKSPACE:
      selected = graphics_key::backspace;
      break;
    case GLFW_KEY_DELETE:
      selected = graphics_key::erase;
      break;
    case GLFW_KEY_TAB:
      selected = graphics_key::tab;
      break;
    case GLFW_KEY_LEFT:
      selected = graphics_key::left;
      break;
    case GLFW_KEY_RIGHT:
      selected = graphics_key::right;
      break;
    case GLFW_KEY_UP:
      selected = graphics_key::up;
      break;
    case GLFW_KEY_DOWN:
      selected = graphics_key::down;
      break;
    }
    if(selected) static_cast<presentation::graphics_menu *>(glfwGetWindowUserPointer(host))->press(*selected, (mods & GLFW_MOD_SHIFT) != 0);
  })};
  auto const previous_character{glfwSetCharCallback(host, [](GLFWwindow *host, unsigned int c){
    static_cast<presentation::graphics_menu *>(glfwGetWindowUserPointer(host))->character(c);
  })};
  bool held{glfwGetMouseButton(host, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS};
  bool applied{false};
  while(window.poll()) {
    if(!window.focused()) {
      glfwWaitEventsTimeout(.05);
      continue;
    }
    bool const mouse{glfwGetMouseButton(host, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS};
    if(mouse && !held) {
      if(auto const pointer{window.cursor_position()}) menu.click(*pointer);
    }
    held = mouse;
    if(menu.result() == presentation::graphics_action::cancel) break;
    if(menu.result() == presentation::graphics_action::apply) {
      try {
        auto const next{menu.value()};
        window.configure(next.video.resolution, next.video.automatic_resolution, menu.window_resize_requested() ? std::optional{next.window_scale} : std::nullopt);
        settings = next;
        applied = true;
        try {
          configuration::save_graphics(directory, settings);
        }
        catch(std::exception const &e) {
          std::cerr << "Graphics applied for this session, but could not save " << configuration::graphics_filename << ": " << e.what() << '\n';
        }
        break;
      } catch(std::exception const &e) {
        std::cerr << e.what() << '\n';
        menu.failed("COULD NOT APPLY DISPLAY SETTINGS");
      }
    }
    auto image{background};
    menu.draw(image);
    window.title("TFX Redux — Graphics");
    window.present(image.colourise(palette));
    glfwWaitEventsTimeout(.01);
  }
  glfwSetCharCallback(host, previous_character);
  window.set_key_callback(previous_key);
  glfwSetWindowUserPointer(host, previous_input);
  return applied;
}
} // anonymous namespace

presentation::configuration_action configure_flight(window &window, resources::executable_tables const &tables,
    configuration::settings &preferences, std::string &recording_name, std::filesystem::path const &directory,
    render::framebuffer const &background, render::palette const &colours, audio::runtime *const sound, bool const quit_prompt, configuration::graphics_settings *const graphics, bool const pilot_ejected) {
  presentation::configuration_audio audio{
    .sound_available{sound && sound->sound_available()},
    .music_available{sound && sound->music_available()},
    .sound_enabled{sound && sound->sound_enabled()},
    .music_enabled{sound && sound->music_enabled()},
    .cd_controls{graphics && !quit_prompt},
    .cd_available{sound && sound->cd_music_available()},
    .cd_enabled{sound && sound->cd_music_enabled()},
  };
  bool const saved_airspeed_thrust{graphics && graphics->airspeed_thrust};
  auto const initial_audio{graphics ? graphics->audio : configuration::audio_preferences{}};
  auto applied_audio{initial_audio};
  presentation::configuration_menu menu{preferences, tables.configuration_widgets(), tables.interface_font(), recording_name, &audio, quit_prompt ? nullptr : graphics, pilot_ejected};
  if(quit_prompt) menu.request_quit();
  auto palette{colours};
  for(unsigned int shade{0}; shade != 16; ++shade) {
    auto const value{static_cast<uint8_t>((shade * 4u << 2) | (shade * 4u >> 4))};
    palette[presentation::dialogue_palette_base + shade] = {value, value, value};
  }
  auto *const host{window.get()};
  auto *const previous_input{glfwGetWindowUserPointer(host)};
  glfwSetWindowUserPointer(host, &menu);
  auto const previous_key{window.set_key_callback([](GLFWwindow *const window, int const key, int const, int const action, int const modifiers){
    if(key != GLFW_KEY_ESCAPE && (action == GLFW_PRESS || action == GLFW_REPEAT)) {
      static_cast<presentation::configuration_menu *>(glfwGetWindowUserPointer(window))->press(make_code(key), (modifiers & GLFW_MOD_SHIFT) != 0);
    }
  })};
  glfwSetInputMode(host, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
  auto result{presentation::configuration_action::quit};
  bool mouse_held{glfwGetMouseButton(host, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS};
  bool escape_held{glfwGetKey(host, GLFW_KEY_ESCAPE) == GLFW_PRESS};
  while(window.poll()) {
    if(!window.focused()) {
      glfwWaitEventsTimeout(.05);
      continue;
    }
    bool const escape{glfwGetKey(host, GLFW_KEY_ESCAPE) == GLFW_PRESS};
    if(escape && !escape_held) {
      if(menu.page() == presentation::configuration_page::volume || menu.page() == presentation::configuration_page::joysticks) menu.press(0x01);
      else {
        result = presentation::configuration_action::resume;
        break;
      }
    }
    escape_held = escape;
    if(!quit_prompt && !menu.entering_recording_name() && (glfwGetKey(host, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS || glfwGetKey(host, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS) && glfwGetKey(host, GLFW_KEY_Q) == GLFW_PRESS) break;
    bool const mouse{glfwGetMouseButton(host, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS};
    if(mouse && !mouse_held) {
      if(auto const pointer{window.cursor_position()}) {
        auto const previous_control{graphics ? graphics->flight_control : std::nullopt};
        auto const previous_device{graphics ? graphics->joystick_device : std::string{}};
        bool const previous_escape_ejects{graphics && graphics->escape_ejects};
        auto const action{menu.click(*pointer)};
        if(graphics && (graphics->flight_control != previous_control || graphics->joystick_device != previous_device || graphics->escape_ejects != previous_escape_ejects)) {
          try {
            // Save the clicked control without copying this launch's display or audio overrides.
            auto saved{configuration::load_graphics(directory)};
            if(graphics->flight_control != previous_control) saved.flight_control = graphics->flight_control;
            if(graphics->joystick_device != previous_device) saved.joystick_device = graphics->joystick_device;
            if(graphics->escape_ejects != previous_escape_ejects) saved.escape_ejects = graphics->escape_ejects;
            configuration::save_graphics(directory, saved);
          } catch(std::exception const &error) {
            std::cerr << "Could not save flight controls: " << error.what() << '\n';
          }
        }
        if(quit_prompt && menu.page() != presentation::configuration_page::confirm_quit) {
          result = presentation::configuration_action::resume;
          break;
        }
        if(action == presentation::configuration_action::graphics && graphics) {
          if(configure_graphics(window, tables, *graphics, directory, background, palette)) {
            result = presentation::configuration_action::resume;
            break;
          }
          mouse_held = glfwGetMouseButton(host, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
          escape_held = glfwGetKey(host, GLFW_KEY_ESCAPE) == GLFW_PRESS;
          continue;
        }
        if(action != presentation::configuration_action::none) {
          result = action;
          break;
        }
      }
    }
    if(mouse && mouse_held && menu.page() == presentation::configuration_page::volume) {
      if(auto const pointer{window.cursor_position()}) menu.drag_volume(*pointer);
    }
    mouse_held = mouse;
    if(sound) {
      if(graphics && (graphics->audio.sound_volume != applied_audio.sound_volume || graphics->audio.music_volume != applied_audio.music_volume)) {
        sound->set_volumes(graphics->audio.sound_volume, graphics->audio.music_volume);
        applied_audio = graphics->audio;
      }
      // Native music-on restarts CD playback. Apply a changed switch once,
      // rather than replaying that command on every open-menu redraw.
      if(audio.sound_enabled != sound->sound_enabled()) sound->enable_sound(audio.sound_enabled);
      if(audio.music_enabled != sound->music_enabled()) sound->enable_music(audio.music_enabled);
      if(audio.cd_enabled != sound->cd_music_enabled()) {
        sound->enable_cd_music(audio.cd_enabled);
        if(graphics) {
          graphics->audio.cd_music = audio.cd_enabled;
          try {
            configuration::save_graphics(directory, *graphics);
          } catch(std::exception const &error) {
            std::cerr << "CD music preference could not be saved: " << error.what() << '\n';
          }
        }
      }
    }
    if(menu.page() == presentation::configuration_page::joysticks) menu.set_joysticks(connected_joysticks());
    auto image{background};
    menu.draw(image);
    if(menu.page() == presentation::configuration_page::confirm_eject) {
      window.title(pilot_ejected ? "TFX Redux — End mission" : "TFX Redux — Eject");
    } else if(menu.page() == presentation::configuration_page::confirm_quit) {
      window.title("TFX Redux — Quit");
    } else {
      window.title(menu.page() == presentation::configuration_page::realism ? "TFX Redux — Realism" : "TFX Redux — Configuration");
    }
    window.present(image.colourise(palette));
    glfwWaitEventsTimeout(.01);
  }
  window.set_key_callback(previous_key);
  glfwSetWindowUserPointer(host, previous_input);
  if(graphics && (graphics->audio.sound_volume != initial_audio.sound_volume || graphics->audio.music_volume != initial_audio.music_volume)) {
    if(sound) sound->set_volumes(graphics->audio.sound_volume, graphics->audio.music_volume);
    try {
      auto saved{configuration::load_graphics(directory)};
      saved.audio.sound_volume = graphics->audio.sound_volume;
      saved.audio.music_volume = graphics->audio.music_volume;
      configuration::save_graphics(directory, saved);
    } catch(std::exception const &error) {
      std::cerr << "Volume settings could not be saved: " << error.what() << '\n';
    }
  }
  if(graphics && graphics->airspeed_thrust != saved_airspeed_thrust) {
    try {
      configuration::save_graphics(directory, *graphics);
    } catch(std::exception const &error) {
      std::cerr << "Airspeed thrust preference could not be saved: " << error.what() << '\n';
    }
  }
  if(!quit_prompt && !configuration::save_preferences(directory, preferences)) std::cerr << "Flight preferences could not be saved: TFX.CFG is missing, empty or too large.\n";
  return result;
}

} // namespace tfx::platform
