#include "text.h"
#include <algorithm>
#include <iterator>
#include <stdexcept>

namespace tfx::presentation {
namespace {

// Whole authored lines from the PAR captions and the English briefing files.
// Apply these before expanding player names and measuring or revealing glyphs.
std::string_view corrected_line(std::string_view const line) {
  struct correction {
    std::string_view printed;
    std::string_view corrected;
  };
  static constexpr correction lines[]{
    {"AN EUROFIGHTER DETACHMENT HAS ARRIVED FROM ITALY",
     "A EUROFIGHTER DETACHMENT HAS ARRIVED FROM ITALY"},
    {"AND SARAJEVO WAS SELECTED FOR IT'S HEADQUATERS, APPARENTLY IN THE",
     "AND SARAJEVO WAS SELECTED FOR ITS HEADQUARTERS, APPARENTLY IN THE"},
    {"AND TAKE OUT ANY SAM SITES ON ROUTE.",
     "AND TAKE OUT ANY SAM SITES EN ROUTE."},
    {"AND UNITED NATION FORCES ARE EN ROUTE TO THE SCENE.",
     "AND UNITED NATIONS FORCES ARE EN ROUTE TO THE SCENE."},
    {"AS AN ESCULATION IN THE CONFLICT IS NOW INEVITABLE.",
     "AS AN ESCALATION IN THE CONFLICT IS NOW INEVITABLE."},
    {"AS THE WAR INTENSIFIED THE UN SECRETARY-GENERAL, BOUTROS-GAHLI,",
     "AS THE WAR INTENSIFIED THE UN SECRETARY-GENERAL, BOUTROS-GHALI,"},
    {"BANDITS HAVE JUST BROKE RADAR TRACK",
     "BANDITS HAVE JUST BROKEN RADAR TRACK"},
    {"DATE: 21TH JANUARY 1997",
     "DATE: 21ST JANUARY 1997"},
    {"FLEETS 200 MILE EXCLUSION ZONE",
     "FLEET'S 200 MILE EXCLUSION ZONE"},
    {"FLY CONDITIONS: HAZARDOUS",
     "FLYING CONDITIONS: HAZARDOUS"},
    {"GOTO READY ROOM.",
     "GO TO READY ROOM."},
    {"IN A VIOLENT COUP BY A LARGE FACTION OF THE NATIONS ARMED",
     "IN A VIOLENT COUP BY A LARGE FACTION OF THE NATION'S ARMED"},
    {"IN AN SPECIAL SECURITY COUNCIL SITTING, A DIFFICULT COMPROMISE",
     "IN A SPECIAL SECURITY COUNCIL SITTING, A DIFFICULT COMPROMISE"},
    {"INPOSING AN ARMS EMBARGO ON THE SIX FORMER YUGOSLAV REPUBLICS.",
     "IMPOSING AN ARMS EMBARGO ON THE SIX FORMER YUGOSLAV REPUBLICS."},
    {"INSTALLATION THEY WERE HELD AT AND RAISE IT TO THE GROUND!",
     "INSTALLATION THEY WERE HELD AT AND RAZE IT TO THE GROUND!"},
    {"IT MAY BE A LIBYIAN SPY PLANE.",
     "IT MAY BE A LIBYAN SPY PLANE."},
    {"ITS A CASE OF NOT IF THEY SEE ACTION.....BUT WHEN.",
     "IT'S A CASE OF NOT IF THEY SEE ACTION.....BUT WHEN."},
    {"LEAD A COORDINATED SURGICAL STRIKE IN AND",
     "LED A COORDINATED SURGICAL STRIKE IN AND"},
    {"LEAD BY BRIGADIER BALL HAVE CAPTURED THE BOSNIAN SERB",
     "LED BY BRIGADIER BALL HAVE CAPTURED THE BOSNIAN SERB"},
    {"LEAD BY THE US MARINES IN AN ATTEMPT TO STOP THE FIGHTING ",
     "LED BY THE US MARINES IN AN ATTEMPT TO STOP THE FIGHTING "},
    {"MERCENARIES.THE PILOTS WERE HAND PICKED, PROBABLY",
     "MERCENARIES. THE PILOTS WERE HAND PICKED, PROBABLY"},
    {"MISSION BRIEF FOR EUROFIGHER BLUE ANGEL SQUADRON",
     "MISSION BRIEF FOR EUROFIGHTER BLUE ANGEL SQUADRON"},
    {"OF AMMUNITIONS FACTORY",
     "OF AN AMMUNITION FACTORY"},
    {"OFFICAL UNITED NATIONS COMMUNICATION",
     "OFFICIAL UNITED NATIONS COMMUNICATION"},
    {"ON SERBIAN AND CROATION COMMAND AND COMMUNICATION",
     "ON SERBIAN AND CROATIAN COMMAND AND COMMUNICATION"},
    {"ONE LANGUAGE AND ONE RELIGION, BUT IT'S CLAN SYSTEM HAS KEPT THE",
     "ONE LANGUAGE AND ONE RELIGION, BUT ITS CLAN SYSTEM HAS KEPT THE"},
    {"PROVIDE CLOSE AIR SUPPORT FOR THE UN SAFEHAVENS",
     "PROVIDE CLOSE AIR SUPPORT FOR THE UN SAFE HAVENS"},
    {"RUETERS:",
     "REUTERS:"},
    {"SAFEHAVENS.",
     "SAFE HAVENS."},
    {"SARAJEVO,THE CAPITAL OF MUSLIM BOSNIA AND MASSIVE",
     "SARAJEVO, THE CAPITAL OF MUSLIM BOSNIA AND MASSIVE"},
    {"TAKE OFF FROM FREINDLY BASE IN COLOMBIA",
     "TAKE OFF FROM FRIENDLY BASE IN COLOMBIA"},
    {"THE RECOVERY OF THE BLACKBOX SHOWS NO EVIDENCE IN YOUR FAVOUR...",
     "THE RECOVERY OF THE BLACK BOX SHOWS NO EVIDENCE IN YOUR FAVOUR..."},
    {"THE SERBIAN AIRFORCE HAS BEEN EFFECTIVELY REMOVED FROM THE",
     "THE SERBIAN AIR FORCE HAS BEEN EFFECTIVELY REMOVED FROM THE"},
    {"THE UNITED NATIONS AIRFORCE HAS CARRIED OUT RAIDS",
     "THE UNITED NATIONS AIR FORCE HAS CARRIED OUT RAIDS"},
    {"THE UNITED NATIONS RAPID DEPLOYMENT FORCE IS TO BE DISPANDED",
     "THE UNITED NATIONS RAPID DEPLOYMENT FORCE IS TO BE DISBANDED"},
    {"THE WARLORDS FORT AND END ANY POSSIBLE THREAT",
     "THE WARLORD'S FORT AND END ANY POSSIBLE THREAT"},
    {"THREATS TO THE PEACE,AND FOR THE SUPPRESSION ",
     "THREATS TO THE PEACE, AND FOR THE SUPPRESSION "},
    {"TO ESCAPE WITH AN OFFICIAL REPREMAND..BUT I DONT WANT",
     "TO ESCAPE WITH AN OFFICIAL REPRIMAND..BUT I DON'T WANT"},
    {"TO SEEK AND DESTROY THE SERBIAN AND CROATION",
     "TO SEEK AND DESTROY THE SERBIAN AND CROATIAN"},
    {"UN WAR SHIP SUNK IN SURPRISE ATTACK",
     "UN WARSHIP SUNK IN SURPRISE ATTACK"},
    {"WARNING LOW VISABILITY",
     "WARNING LOW VISIBILITY"},
    {"WAS NEGOCIATED",
     "WAS NEGOTIATED"},
    {"WE HOPE THIS WILL FORCE THE SERB AND CROATIONS TO THE CONFERNCE TABLE",
     "WE HOPE THIS WILL FORCE THE SERBS AND CROATIANS TO THE CONFERENCE TABLE"},
    {"WELL DONE, LETS CALL IT A DAY.",
     "WELL DONE, LET'S CALL IT A DAY."},
    {"YOURE NOT THE KIND OF PILOT WE WANT IN THIS OUTFIT...",
     "YOU'RE NOT THE KIND OF PILOT WE WANT IN THIS OUTFIT..."},
  };
  auto const found{std::ranges::find(lines, line, &correction::printed)};
  return found == std::end(lines) ? line : found->corrected;
}

std::string substitute(std::string_view const line, variables const &state) {
  // Native 0xb14dc recognises a variable up to a space or terminator, and formats numeric values as signed long.
  std::string result;
  unsigned int cursor{0};
  while(cursor < line.size() && line[cursor]) {
    if(line[cursor] != '%') {
      result.push_back(line[cursor++]);
      continue;
    }
    std::string name;
    while(++cursor < line.size() && line[cursor] && line[cursor] != ' ') {
      char const letter{line[cursor]};
      name.push_back(letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter + ('a' - 'A')) : letter);
    }
    auto const found{state.find(name)};
    if(found == state.end()) throw std::runtime_error{"undefined presentation variable: " + name};
    if(auto const number{std::get_if<uint32_t>(&found->second)}) {
      result += std::to_string(std::bit_cast<int32_t>(*number));
    } else {
      result += std::get<std::string>(found->second);
    }
  }
  return result;
}

} // anonymous namespace

prepared_text prepare_text(text_block const &source, variables const &state, presentation::fonts const &fonts, external_text resolve, caption_spelling const spelling) {
  std::string raw{source.text};
  unsigned int constexpr maximum_external_depth{32};
  unsigned int constexpr maximum_lines{20};
  unsigned int constexpr line_buffer_bytes{80};
  // A caret replaces the whole text block with the named language file, preserving its drawing settings.
  for(unsigned int depth{0};; ++depth) {
    auto const caret{raw.find('^')};
    if(caret == std::string::npos) break;
    if(!resolve) throw std::runtime_error{"presentation text needs its external language resource"};
    if(depth == maximum_external_depth) throw std::runtime_error{"external presentation text refers to itself"};
    auto const begin{caret + 1};
    auto const end{raw.find_first_of(std::string_view{"\r\n \t\0", 5}, begin)};
    raw = resolve(std::string_view{raw}.substr(begin, end == std::string::npos ? end : end - begin));
  }
  prepared_text result{
    .lines{},
    .font{source.font},
    .colour{source.colour},
    .shadow{source.shadow},
  };
  unsigned int cursor{0};
  while(cursor < raw.size()) {
    std::string line;
    while(cursor < raw.size() && raw[cursor] != '\r' && raw[cursor] != '\n') {
      char const letter{raw[cursor++]};
      line.push_back(letter >= 'a' && letter <= 'z' ? static_cast<char>(letter - ('a' - 'A')) : letter);
    }
    line = substitute(spelling == caption_spelling::corrected ? corrected_line(line) : std::string_view{line}, state);
    // The shipped text fits the native twenty 80-byte buffers; reject overflow instead of corrupting adjacent rows/state.
    if(result.lines.size() == maximum_lines || line.size() >= line_buffer_bytes) throw std::runtime_error{"presentation text exceeds the native line buffers"};
    int16_t const width{math::signed_word(static_cast<uint16_t>(fonts.measure(source.font, line)))};
    int x{source.position.x};
    if(source.alignment == text_alignment::right) {
      x += render::screen_width - 1 - width;
    } else if(source.alignment == text_alignment::centred) {
      x += render::centre_x - width / 2;
    } else if(source.alignment != text_alignment::left) throw std::runtime_error{"unknown native text alignment"};
    int const y{source.position.y + static_cast<int>(result.lines.size()) * static_cast<int>(fonts.line_height(source.font))};
    result.characters = static_cast<uint16_t>(result.characters + line.size());
    result.lines.push_back({
      .text{std::move(line)},
      .position{math::signed_word(static_cast<uint16_t>(x)), math::signed_word(static_cast<uint16_t>(y))},
      .width{width},
    });
    if(cursor < raw.size()) cursor += raw[cursor] == '\r' ? 2 : 1;             // The original consumes two bytes for CR, even without LF.
  }
  return result;
}

text_reveal::text_reveal(uint16_t const characters, text_counter const initial_counter)
  : total{characters},
    progress{.previous{initial_counter}} {}

bool text_reveal::advance(text_counter const counter, bool const skip) {
  // Native 0xb1b28 / 0xb1268 / 0xb1c16: Space completes the current reveal before the frame's clock increment.
  bool const consumed{skip && math::signed_word(progress.visible) < math::signed_word(total)};
  if(consumed) progress.visible = total;
  int const elapsed{math::signed_word(static_cast<uint16_t>(counter - progress.previous))};
  progress.previous = counter;
  int constexpr minimum_increment{1};
  int constexpr maximum_increment{50};
  int constexpr ticks_per_character{2};
  progress.remainder = static_cast<uint16_t>(progress.remainder + std::clamp(elapsed, minimum_increment, maximum_increment));
  int const characters{math::signed_word(progress.remainder) / ticks_per_character};
  progress.visible = static_cast<uint16_t>(progress.visible + characters);
  progress.remainder = static_cast<uint16_t>(progress.remainder - characters * ticks_per_character);
  if(math::signed_word(progress.visible) > math::signed_word(total)) progress.visible = total;
  return consumed;
}

reveal_progress const &text_reveal::state() const {
  return progress;
}

void draw_text(render::framebuffer &target, prepared_text const &text, presentation::fonts const &fonts, unsigned int characters, render::framebuffer *const coverage) {
  for(auto const &line : text.lines) {
    auto const count{std::min(characters, static_cast<unsigned int>(line.text.size()))};
    auto const visible{std::string_view{line.text}.substr(0, count)};
    vec2<int> const position{line.position.x, line.position.y};
    if(text.shadow) fonts.draw(target, text.font, position + vec2<int>{1, 1}, visible, 0, coverage);
    fonts.draw(target, text.font, position, visible, text.colour, coverage);
    characters -= count;
    if(!characters) break;
  }
}

} // namespace tfx::presentation
