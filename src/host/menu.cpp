// The Escape menu: the choices, their keys, their explanations and the presses that start a game (Stage I5, T-I5-1).
#include "menu.hpp"
#include "resolutions.hpp"

#include "menu_text.hpp"

#include <algorithm>
#include <cstdio>

namespace menu {

// What each game changes: the start level (ghost speed, F16) and Pac-Man's speed (F10). Game 1 starts at level 8, game 2 at 10, 3 at 4, 4 at 6,
// then the same four again; Pac-Man is slower in games 7, 8 and 1 (his speed seed comes from the game number).
GameInfo gameInfo(int game)
{
  static constexpr int levels[kGames] = {8, 10, 4, 6, 8, 10, 4, 6};
  const int g = std::clamp(game, 1, kGames);
  return {levels[g - 1], g == 1 || g == 7 || g == 8};
}

// Where the game's counter stands as a step of the 16 (0 = byte value 2). A byte outside 2..$11 is treated as the power-on value 6.
static int stepOf(std::uint8_t gameSelect) { return (gameSelect < 2 || gameSelect > 0x11) ? 4 : gameSelect - 2; }

int gameOfSelect(std::uint8_t gameSelect) { return (stepOf(gameSelect) / 2 + 6) % kGames + 1; }

bool twoPlayersOfSelect(std::uint8_t gameSelect) { return (stepOf(gameSelect) & 1) != 0; }

int pressesNeeded(std::uint8_t currentGameSelect, int game, bool twoPlayers)
{
  const int target = (4 + 2 * (std::clamp(game, 1, kGames) - 1) + (twoPlayers ? 1 : 0)) % 16;  // game 1, one player, is step 4 (byte value 6)
  return (target - stepOf(currentGameSelect) + 16) % 16;
}

std::vector<std::string> wrap(const std::string& text, int width)
{
  std::vector<std::string> lines;
  std::string line, word;
  auto flush = [&]() {
    if(word.empty()) return;
    if(!line.empty() && static_cast<int>(line.size() + 1 + word.size()) > width) { lines.push_back(line); line.clear(); }
    line += (line.empty() ? "" : " ") + word;
    word.clear();
  };
  for(char c : text) {
    if(c == ' ') flush(); else word += c;
  }
  flush();
  if(!line.empty()) lines.push_back(line);
  return lines;
}

const std::vector<Item>& Menu::items()
{
  static const std::vector<Item> all = {Item::Resume, Item::NewGame, Item::GameOptions, Item::Graphics, Item::SoundOptions, Item::ControlOptions, Item::Achievements, Item::Statistics, Item::ResetDefaults, Item::Quit};
  return all;
}

const std::vector<Item>& Menu::controlItems()
{
  static const std::vector<Item> all = {Item::ControlDevice, Item::KeyboardKeys, Item::RumbleMotors, Item::LightBar, Item::SwapPads, Item::Back};
  return all;
}

const std::vector<Item>& Menu::keyItems()
{
  static const std::vector<Item> all = [] {
    std::vector<Item> rows(10, Item::KeyRow);
    rows.push_back(Item::ResetKeys);
    rows.push_back(Item::Back);
    return rows;
  }();
  return all;
}

const std::vector<Item>& Menu::newGameItems()
{
  static const std::vector<Item> all = {Item::NewGameNo, Item::NewGameYes};
  return all;
}

const std::vector<Item>& Menu::restoreItems()
{
  static const std::vector<Item> all = {Item::RestoreNo, Item::RestoreYes};
  return all;
}

const std::vector<Item>& Menu::quitItems()
{
  static const std::vector<Item> all = {Item::QuitNo, Item::QuitYes};
  return all;
}

const std::vector<Item>& Menu::achievementItems()
{
  static const std::vector<Item> all = [] {
    std::vector<Item> rows(achievements::kCount, Item::Achievement);
    rows.push_back(Item::Back);
    return rows;
  }();
  return all;
}

const std::vector<Item>& Menu::statItems()
{
  static const std::vector<Item> all = [] {
    std::vector<Item> rows(stats::kCount, Item::Stat);
    rows.push_back(Item::Back);
    return rows;
  }();
  return all;
}

const std::vector<Item>& Menu::soundItems()
{
  static const std::vector<Item> all = {Item::Volume, Item::Mute, Item::OutputFilter, Item::Back};
  return all;
}

const std::vector<Item>& Menu::gameItems()
{
  static const std::vector<Item> all = {Item::Game, Item::Players, Item::LeftDifficulty, Item::RightDifficulty, Item::Back};
  return all;
}

const std::vector<Item>& Menu::graphicsItems()
{
  static const std::vector<Item> all = {Item::FrameRate, Item::FrameCounter, Item::DisplayMode, Item::Resolution, Item::Scaling, Item::Background, Item::TvType, Item::Crt, Item::Hdr, Item::HdrHighlights, Item::Preview, Item::AutoPause, Item::Back};
  return all;
}

const std::vector<Item>& Menu::shown() const
{
  switch(page_) {
    case Page::GameOptions: return gameItems();
    case Page::Graphics: return graphicsItems();
    case Page::Sound: return soundItems();
    case Page::Controls: return controlItems();
    case Page::Keys: return keyItems();
    case Page::Achievements: return achievementItems();
    case Page::Statistics: return statItems();
    case Page::ConfirmQuit: return quitItems();
    case Page::ConfirmRestore: return restoreItems();
    case Page::ConfirmNewGame: return newGameItems();
    case Page::Main: break;
  }
  return items();
}

void Menu::open(const Choice& current)
{
  choice_ = current;
  choice_.game = std::clamp(choice_.game, 1, kGames);
  cursor_ = 0;
  page_ = Page::Main;
  previewing_ = false;
  open_ = true;
}

// A row the mouse can mark: not while the menu waits for a key or hides itself, and not a row the keys skip (a pad's fixed buttons have no Change bindings).
bool Menu::pointerMove(int row)
{
  if(!open_ || previewing_ || capturing_ || row < 0 || row >= static_cast<int>(shown().size())) return false;
  if(page_ == Page::Controls && shown()[static_cast<std::size_t>(row)] == Item::KeyboardKeys && view_ != 0) return false;
  cursor_ = row;
  return true;
}

// Rows that hold a value: a click on the left half is Left, on the right half Right. Every other row answers a click as it answers Enter.
static bool holdsValue(Item item)
{
  switch(item) {
    case Item::Game: case Item::Players: case Item::LeftDifficulty: case Item::RightDifficulty: case Item::FrameRate: case Item::FrameCounter: case Item::DisplayMode: case Item::Resolution: case Item::Scaling:
    case Item::Crt: case Item::Hdr: case Item::HdrHighlights: case Item::Background: case Item::TvType: case Item::Volume: case Item::Mute: case Item::OutputFilter:
    case Item::ControlDevice: case Item::RumbleMotors: case Item::LightBar: case Item::AutoPause: return true;
    default: return false;
  }
}

Result Menu::pointerClick(int row, bool rightHalf)
{
  if(!open_) return Result::None;
  if(previewing_ || capturing_) return press(Key::Enter);   // any click brings the menu back or cancels the wait, as any key does
  if(!pointerMove(row)) return Result::None;
  return press(holdsValue(cursor()) ? (rightHalf ? Key::Right : Key::Left) : Key::Enter);
}

Result Menu::press(Key key)
{
  if(!open_) return Result::None;
  const int count = static_cast<int>(shown().size());
  if(previewing_) { previewing_ = false; return Result::None; }  // any key brings the menu back
  if(capturing_) { capturing_ = false; note_.clear(); return Result::None; }   // a pad or menu key while waiting for a key cancels
  if(key == Key::Escape && page_ == Page::Keys) { page_ = Page::Controls; cursor_ = 1; note_.clear(); return Result::None; }
  if(key == Key::Escape && page_ != Page::Main) { leaveSubPage(); return Result::None; }
  if(key == Key::Escape) { open_ = false; return Result::Resume; }
  const auto offered = [&](int at) { return !(page_ == Page::Controls && shown()[static_cast<std::size_t>(at)] == Item::KeyboardKeys && view_ != 0); };   // a pad's buttons are fixed: Change bindings is greyed and skipped
  if(key == Key::Up) { do cursor_ = (cursor_ + count - 1) % count; while(!offered(cursor_)); return Result::None; }
  if(key == Key::Down) { do cursor_ = (cursor_ + 1) % count; while(!offered(cursor_)); return Result::None; }
  const int step = key == Key::Left ? -1 : 1;  // Right and Enter both move a value on
  switch(cursor()) {
    case Item::Game:
      choice_.game = (choice_.game - 1 + step + kGames) % kGames + 1;
      return Result::None;
    case Item::GameOptions: if(key == Key::Enter) { page_ = Page::GameOptions; cursor_ = 0; } return Result::None;
    case Item::Graphics: if(key == Key::Enter) { page_ = Page::Graphics; cursor_ = 0; } return Result::None;
    case Item::SoundOptions: if(key == Key::Enter) { page_ = Page::Sound; cursor_ = 0; } return Result::None;
    case Item::ControlOptions: if(key == Key::Enter) { page_ = Page::Controls; cursor_ = 0; } return Result::None;
    case Item::Achievements: if(key == Key::Enter) { page_ = Page::Achievements; cursor_ = 0; } return Result::None;
    case Item::Achievement: return Result::None;
    case Item::Statistics: if(key == Key::Enter) { page_ = Page::Statistics; cursor_ = 0; } return Result::None;
    case Item::Stat: return Result::None;
    case Item::ControlDevice: view_ = (view_ + 3 + (key == Key::Left ? -1 : 1)) % 3; return Result::None;
    case Item::KeyboardKeys: if(key == Key::Enter && view_ == 0) { page_ = Page::Keys; cursor_ = 0; slot_ = 0; note_.clear(); } return Result::None;
    case Item::KeyRow:
      if(key == Key::Enter) { capturing_ = true; note_.clear(); }
      else slot_ = 1 - slot_;
      return Result::None;
    case Item::ResetKeys: if(key == Key::Enter) { choice_.keys = controls::defaultKeys(); note_ = "The keys are back to the usual ones."; } return Result::None;
    case Item::RumbleMotors: choice_.rumble = feedback::nextRumble(choice_.rumble, step); return Result::None;
    case Item::LightBar: choice_.lightBar = !choice_.lightBar; return Result::None;
    case Item::SwapPads: return key == Key::Enter && choice_.padCount >= 2 ? Result::SwapPads : Result::None;
    case Item::AutoPause: choice_.autoPause = !choice_.autoPause; return Result::None;
    case Item::Volume:   // a slider in steps of 5, like the HDR highlights: Left and Right stop at the ends, Enter goes round
      if(key == Key::Enter) choice_.volume = (choice_.volume + 5) % 105;
      else choice_.volume = std::clamp(choice_.volume + 5 * step, 0, 100);
      return Result::None;
    case Item::Mute: choice_.muted = !choice_.muted; return Result::None;
    case Item::OutputFilter: choice_.soundFilter = (choice_.soundFilter + (step < 0 ? 2 : 1)) % 3; return Result::None;
    case Item::Back: if(key == Key::Enter) { if(page_ == Page::Keys) { page_ = Page::Controls; cursor_ = 1; note_.clear(); } else leaveSubPage(); } return Result::None;
    case Item::Background: choice_.background = background::next(choice_.background, step); return Result::None;
    case Item::Preview: if(key == Key::Enter) previewing_ = true; return Result::None;
    case Item::Players: choice_.twoPlayers = !choice_.twoPlayers; return Result::None;
    case Item::LeftDifficulty: choice_.leftA = !choice_.leftA; return Result::None;
    case Item::RightDifficulty: choice_.rightA = !choice_.rightA; return Result::None;
    case Item::TvType: choice_.blackWhite = !choice_.blackWhite; return Result::None;
    case Item::FrameRate:
      do choice_.frameRate = framerate::next(choice_.frameRate, step);
      while(!choice_.smoothAvailable && framerate::smooth(choice_.frameRate));   // a program without smooth motion goes round 30 and 60 only
      return Result::None;
    case Item::FrameCounter: choice_.frameCounter = !choice_.frameCounter; return Result::None;
    case Item::DisplayMode: choice_.fullscreen = !choice_.fullscreen; return Result::None;
    case Item::Resolution: {   // every size of the list in turn, round; a size from the list makes the window that size (and leaves fullscreen)
      const int now = resolutionIndex(choice_.windowW, choice_.windowH);
      const int next = now < 0 ? (step < 0 ? kResolutionCount - 1 : 0) : (now + step + kResolutionCount) % kResolutionCount;
      choice_.windowW = kResolutions[next].w; choice_.windowH = kResolutions[next].h;
      choice_.fullscreen = false;
      return Result::None;
    }
    case Item::Scaling: choice_.sharp = !choice_.sharp; return Result::None;
    case Item::Crt: choice_.crt = crt::next(choice_.crt, step); return Result::None;
    case Item::Hdr: choice_.hdr = !choice_.hdr; return Result::None;
    case Item::HdrHighlights:   // a slider in steps of 5; Left and Right stop at the ends, Enter goes round
      if(key == Key::Enter) choice_.hdrStrength = (choice_.hdrStrength + 5) % 105;
      else choice_.hdrStrength = std::clamp(choice_.hdrStrength + 5 * step, 0, 100);
      return Result::None;
    case Item::ResetDefaults: if(key == Key::Enter) { page_ = Page::ConfirmRestore; cursor_ = 0; } return Result::None;   // "Restore defaults?", on No
    case Item::RestoreNo: if(key == Key::Enter) leaveSubPage(); return Result::None;
    case Item::RestoreYes: if(key == Key::Enter) { restoreDefaults(); leaveSubPage(); } return Result::None;   // back on the main page, on Restore Defaults
    case Item::Resume: if(key == Key::Enter) { open_ = false; return Result::Resume; } return Result::None;
    case Item::NewGame: if(key == Key::Enter) { page_ = Page::ConfirmNewGame; cursor_ = 0; } return Result::None;   // "New game?", on No
    case Item::NewGameNo: if(key == Key::Enter) leaveSubPage(); return Result::None;
    case Item::NewGameYes: if(key == Key::Enter) { open_ = false; return Result::NewGame; } return Result::None;
    case Item::Quit: if(key == Key::Enter) { page_ = Page::ConfirmQuit; cursor_ = 0; } return Result::None;   // "Really quit?", on No
    case Item::QuitNo: if(key == Key::Enter) leaveSubPage(); return Result::None;
    case Item::QuitYes: if(key == Key::Enter) { open_ = false; return Result::Quit; } return Result::None;
  }
  return Result::None;
}

bool Menu::captureKey(int scancode)
{
  if(!open_ || !capturing_) return false;
  if(scancode == SDL_SCANCODE_ESCAPE) { capturing_ = false; note_.clear(); return true; }
  const auto action = static_cast<controls::Action>(cursor_);
  const int code = scancode == SDL_SCANCODE_DELETE ? 0 : scancode;
  if(!controls::bindKey(choice_.keys, action, slot_, code)) { note_ = "That key keeps its job in the window (Esc, Enter, Delete, F1, F7, F11, 1 to 5). Try another."; return true; }
  capturing_ = false;
  note_.clear();
  return true;
}

// Every choice the menu offers goes back to what a first start has (the game, one player, both difficulties B, colour; the picture, sound and controls as shipped).
// What the menu only shows (the achievements, the totals, the facts about this PC) stays as it is.
void Menu::restoreDefaults()
{
  const Choice keep = choice_;
  choice_ = Choice{};
  choice_.smoothAvailable = keep.smoothAvailable;
  choice_.hdrWindows = keep.hdrWindows;
  choice_.pad = keep.pad;
  choice_.padConnected = keep.padConnected;
  choice_.padCount = keep.padCount;
  choice_.keys = keep.keys;   // Restore Defaults leaves the keys as they are (Reset keys puts them back)
  choice_.progress = keep.progress;
  choice_.totals = keep.totals;
  if(!choice_.smoothAvailable && framerate::smooth(choice_.frameRate)) choice_.frameRate = framerate::Rate::Fps60;
}

void Menu::leaveSubPage()
{
  const Item opener = page_ == Page::GameOptions ? Item::GameOptions : page_ == Page::Sound ? Item::SoundOptions : page_ == Page::Controls ? Item::ControlOptions : page_ == Page::Keys ? Item::KeyboardKeys : page_ == Page::Achievements ? Item::Achievements : page_ == Page::Statistics ? Item::Statistics : page_ == Page::ConfirmQuit ? Item::Quit : page_ == Page::ConfirmRestore ? Item::ResetDefaults : page_ == Page::ConfirmNewGame ? Item::NewGame : Item::Graphics;
  page_ = Page::Main;
  cursor_ = static_cast<int>(std::find(items().begin(), items().end(), opener) - items().begin());
}

std::vector<std::string> Menu::rows() const
{
  char text[96];
  std::vector<std::string> out;
  for(std::size_t index = 0; index < shown().size(); ++index) {
    const Item item = shown()[index];
    switch(item) {
      case Item::Resume: std::snprintf(text, sizeof text, "Resume"); break;
      case Item::NewGame: std::snprintf(text, sizeof text, "New game"); break;
      case Item::Game: std::snprintf(text, sizeof text, "Game:             < %d of %d >", choice_.game, kGames); break;
      case Item::Players: std::snprintf(text, sizeof text, "Players:          < %d >", choice_.twoPlayers ? 2 : 1); break;
      case Item::LeftDifficulty: std::snprintf(text, sizeof text, "Left difficulty:  < %c >", choice_.leftA ? 'A' : 'B'); break;
      case Item::RightDifficulty: std::snprintf(text, sizeof text, "Right difficulty: < %c >", choice_.rightA ? 'A' : 'B'); break;
      case Item::FrameRate: std::snprintf(text, sizeof text, "Frame rate:       < %s >", framerate::title(choice_.frameRate)); break;
      case Item::FrameCounter: std::snprintf(text, sizeof text, "Frame counter:    < %s >", choice_.frameCounter ? "On" : "Off"); break;
      case Item::DisplayMode: std::snprintf(text, sizeof text, "Display mode:    < %s >", choice_.fullscreen ? "Borderless fullscreen" : "Windowed"); break;
      case Item::Resolution: {
        const int now = resolutionIndex(choice_.windowW, choice_.windowH);
        if(choice_.fullscreen) std::snprintf(text, sizeof text, "Resolution:      < %d x %d >", choice_.desktopW, choice_.desktopH);
        else if(now >= 0) std::snprintf(text, sizeof text, "Resolution:      < %d x %d (%s) >", kResolutions[now].w, kResolutions[now].h, kResolutions[now].ratio);
        else std::snprintf(text, sizeof text, "Resolution:      < %d x %d (window) >", choice_.windowW, choice_.windowH);
        break;
      }
      case Item::Scaling: std::snprintf(text, sizeof text, "Scaling:          < %s >", choice_.sharp ? "Sharp" : "Fill"); break;
      case Item::Crt: std::snprintf(text, sizeof text, "CRT filter:   < %s >", crt::title(choice_.crt)); break;
      case Item::Hdr: std::snprintf(text, sizeof text, "HDR:              < %s >", choice_.hdr ? "On" : "Off"); break;
      case Item::HdrHighlights: {
        const int filled = choice_.hdrStrength / 5;   // 20 steps
        std::string bar(static_cast<std::size_t>(filled), '#');
        bar.append(static_cast<std::size_t>(20 - filled), '-');
        std::snprintf(text, sizeof text, "HDR highlights:   < [%s] %3d%% >", bar.c_str(), choice_.hdrStrength);
        break;
      }
      case Item::Volume: {
        const int filled = choice_.volume / 5;   // 20 steps
        std::string bar(static_cast<std::size_t>(filled), '#');
        bar.append(static_cast<std::size_t>(20 - filled), '-');
        std::snprintf(text, sizeof text, "Master volume: < [%s] %3d%% >", bar.c_str(), choice_.volume);
        break;
      }
      case Item::Mute: std::snprintf(text, sizeof text, "Mute: < %s >", choice_.muted ? "On" : "Off"); break;
      case Item::OutputFilter: std::snprintf(text, sizeof text, "Output filter: < %s >", choice_.soundFilter == 1 ? "Soft" : choice_.soundFilter == 2 ? "Warm" : "Off"); break;
      case Item::SoundOptions: std::snprintf(text, sizeof text, "Sound"); break;
      case Item::ControlOptions: std::snprintf(text, sizeof text, "Controls"); break;
      case Item::ControlDevice: std::snprintf(text, sizeof text, "Device:   < %s >", view_ == 0 ? "Keyboard" : view_ == 1 ? "Xbox pad" : "PlayStation pad"); break;
      case Item::KeyboardKeys: std::snprintf(text, sizeof text, view_ == 0 ? "Change bindings" : "Change bindings: keyboard only"); break;
      case Item::ResetKeys: std::snprintf(text, sizeof text, "Reset keys to the usual ones"); break;
      case Item::KeyRow: {
        const auto action = static_cast<controls::Action>(index);
        std::string shown[2];
        for(int slot = 0; slot < 2; ++slot) {
          std::string k = controls::keyName(choice_.keys[index][static_cast<std::size_t>(slot)]);
          if(capturing_ && static_cast<int>(index) == cursor_ && slot == slot_) k = "press a key";
          shown[slot] = static_cast<int>(index) == cursor_ && slot == slot_ ? "[" + k + "]" : k;
        }
        std::snprintf(text, sizeof text, "%-17s %s   %s", (std::string(controls::actionTitle(action)) + ":").c_str(), shown[0].c_str(), shown[1].c_str());
        break;
      }
      case Item::RumbleMotors: std::snprintf(text, sizeof text, "Vibration: < %s >", feedback::rumbleTitle(choice_.rumble)); break;
      case Item::SwapPads: std::snprintf(text, sizeof text, "Swap pads 1 and 2: %s", choice_.padCount >= 2 ? "Enter" : "(needs two pads)"); break;
      case Item::LightBar: std::snprintf(text, sizeof text, "Light bar: < %s >", choice_.lightBar ? "On" : "Off"); break;
      case Item::AutoPause: std::snprintf(text, sizeof text, "Pause when left: < %s >", choice_.autoPause ? "On" : "Off"); break;
      case Item::TvType: std::snprintf(text, sizeof text, "TV type:      < %s >", choice_.blackWhite ? "Black & white" : "Colour"); break;
      case Item::GameOptions: std::snprintf(text, sizeof text, "Game options"); break;
      case Item::Graphics: std::snprintf(text, sizeof text, "Graphics options"); break;
      case Item::ResetDefaults: std::snprintf(text, sizeof text, "Restore defaults"); break;
      case Item::Quit: std::snprintf(text, sizeof text, "Quit game"); break;
      case Item::NewGameNo: std::snprintf(text, sizeof text, "No"); break;
      case Item::NewGameYes: std::snprintf(text, sizeof text, "Yes"); break;
      case Item::RestoreNo: std::snprintf(text, sizeof text, "No"); break;
      case Item::RestoreYes: std::snprintf(text, sizeof text, "Yes"); break;
      case Item::QuitNo: std::snprintf(text, sizeof text, "No"); break;
      case Item::QuitYes: std::snprintf(text, sizeof text, "Yes"); break;
      case Item::Background: std::snprintf(text, sizeof text, "Background:   < %s >", background::title(choice_.background)); break;
      case Item::Preview: std::snprintf(text, sizeof text, "Hide this menu to look at the background"); break;
      case Item::Back: std::snprintf(text, sizeof text, "Back"); break;
      case Item::Achievements: std::snprintf(text, sizeof text, "Achievements  (%d of %d)", choice_.progress.count(), achievements::kCount); break;
      case Item::Statistics: std::snprintf(text, sizeof text, "Statistics"); break;
      case Item::Stat: std::snprintf(text, sizeof text, "%s", stats::rowText(static_cast<int>(index), choice_.totals).c_str()); break;
      case Item::Achievement: std::snprintf(text, sizeof text, "[%c] %s", choice_.progress.has(static_cast<int>(index)) ? 'x' : ' ', achievements::definition(static_cast<int>(index)).title); break;
    }
    out.push_back(std::string(static_cast<int>(index) == cursor_ ? "> " : "  ") + text);
  }
  return out;
}

static void appendAutoPauseText(std::vector<std::string>& out, int width)
{
  for(const std::string& line : wrap("On: the menu opens by itself, so the game waits, when another window comes to the front, when this one is minimised, or when a "
                                     "game pad is unplugged. Off: the game goes on. It takes effect at once.", width)) out.push_back(line);
}

// The table of the eight games in the explanation of the Game row: the start level and Pac-Man's speed, the chosen game marked.
static void appendGameTable(std::vector<std::string>& out, int chosen)
{
      out.push_back("  Game   Start level   Pac-Man");
      for(int g = 1; g <= kGames; ++g) {
        const GameInfo info = gameInfo(g);
        char line[64];
        std::snprintf(line, sizeof line, "%s%d      %2d            %s", g == chosen ? "> " : "  ", g, info.startLevel, info.slowPacman ? "slower" : "faster");
        out.push_back(line);
      }
}

// The explanation of the Game row: what differs between the games, the table, and Pac-Man's speed.
static void appendGameText(std::vector<std::string>& out, int width, int chosen)
{
  auto paragraph = [&](const std::string& text) {
    for(const std::string& line : wrap(text, width)) out.push_back(line);
  };
  paragraph("The console's Game Select offers 8 games, each for one or two players. They differ in only two things: how fast the ghosts are (the game starts at a level; the "
            "ghosts get faster with the level, and every maze you clear adds one level, up to level 14) and how fast Pac-Man moves.");
  out.push_back("");
  appendGameTable(out, chosen);
  out.push_back("");
  paragraph("Pac-Man: slower = 0.56 pixel a frame, faster = 0.69 pixel a frame (about 20 percent quicker). The game number is the same for one or two players (see Players).");
}

// The explanation of the marked row. Times are frames at the console's 59.92 a second. All of it comes from the original program's code
// (docs\F9_INPUT.md, F10, F15, F16); the game number, level and Pac-Man's speed are also checked by `pacman2600 --menu-check`.
std::vector<std::string> Menu::explanation(int width) const
{
  std::vector<std::string> out;
  auto paragraph = [&](const std::string& text) {
    for(const std::string& line : wrap(text, width)) out.push_back(line);
  };
  switch(cursor()) {
    case Item::Resume:
      paragraph("Close the menu and carry on from the same moment. (Esc does the same.)");
      break;
    case Item::NewGame:
      paragraph("Start a new game with the choices below, as if you had set the console's switches, chosen the game with Game Select and pressed Game Reset. "
                "The game in progress is lost.");
      break;
    case Item::Game:
      appendGameText(out, width, choice_.game);
      break;
    case Item::Players:
    case Item::LeftDifficulty:
    case Item::RightDifficulty:
      appendPlayersText(out, width, cursor());
      break;
    case Item::FrameRate:
      appendFrameRateText(out, width, choice_.smoothAvailable);
      break;
    case Item::DisplayMode:
      paragraph("A window you can resize and move, or the picture over the whole screen without a frame (Alt+Enter also switches).");
      break;
    case Item::Scaling:
      paragraph("Fill draws the picture as large as fits. Sharp makes it grow in whole steps, so that every row of the game is the same height; the black border can be wider.");
      break;
    case Item::Resolution:
      paragraph("The size of the window: 20 sizes in four shapes (4:3, 16:9, 16:10, 21:9). A choice puts the game in a window of that size. In fullscreen the row shows the size of the screen.");
      break;
    case Item::FrameCounter:
      paragraph("Shows a small counter in the top left corner of the window: how many different pictures are shown each second. Nothing else changes.");
      break;
    case Item::Crt:
      appendCrtText(out, width, choice_.crt);
      break;
    case Item::Hdr:
    case Item::HdrHighlights:
      appendHdrText(out, width, choice_.hdrWindows, cursor() == Item::HdrHighlights);
      break;
    case Item::SwapPads:
      appendSwapText(out, width, choice_.padCount);
      break;
    case Item::ControlDevice:
      appendControlsText(out, width, choice_.keys, false, view_, choice_.pad, choice_.padConnected, note_);
      break;
    case Item::ControlOptions:
    case Item::RumbleMotors:
    case Item::LightBar:
      appendFeedbackText(out, width, choice_.padConnected);
      break;
    case Item::AutoPause: appendAutoPauseText(out, width); break;
    case Item::KeyboardKeys:
    case Item::KeyRow:
    case Item::ResetKeys:
      appendControlsText(out, width, choice_.keys, cursor() == Item::KeyboardKeys || cursor() == Item::KeyRow || cursor() == Item::ResetKeys, view_, choice_.pad, choice_.padConnected, note_);
      break;
    case Item::Volume:
    case Item::Mute:
    case Item::OutputFilter:
    case Item::SoundOptions:
      appendSoundText(out, width, cursor());
      break;
    case Item::Achievements: case Item::Achievement: appendAchievementText(out, width, cursor() == Item::Achievement ? cursor_ : -1, choice_.progress); break;
    case Item::Statistics: case Item::Stat: appendStatsText(out, width, cursor() == Item::Stat ? cursor_ : -1, choice_.totals); break;
    case Item::TvType:
      paragraph("The console's TV Type switch. Colour is the usual setting. Black & white makes the game use shades of grey, as it did on a black and white TV. "
                "Nothing else changes. It takes effect at once.");
      break;
    case Item::GameOptions:
      paragraph("The game to play (1 to 8), one or two players, and the left and right difficulty switches. New game starts with these choices. Enter opens the page.");
      break;
    case Item::Graphics:
      paragraph("How the picture looks: what fills the space around it, and the TV type (colour or black and white). Enter opens the page.");
      break;
    case Item::ResetDefaults:
      paragraph("Puts every choice in this menu back to what the program had at its first start: game 1 for one player, both difficulty switches B, colour, "
                "the standard picture, sound and controls. Enter asks first (No is marked); Yes restores. Your achievements and statistics are not touched. "
                "It takes effect at once and the game is not restarted.");
      break;
    case Item::NewGameNo:
      paragraph("Do not start a new game: back to the menu. (Esc does the same.)");
      break;
    case Item::NewGameYes:
      paragraph("Start a new game now with the Game options. The game in progress is lost; your achievements and statistics are kept.");
      break;
    case Item::RestoreNo:
      paragraph("Do not restore: back to the menu with every setting as it is. (Esc does the same.)");
      break;
    case Item::RestoreYes:
      paragraph("Put every choice in this menu back to its first-start value now. The game is not restarted; your achievements and statistics are not touched.");
      break;
    case Item::Quit:
      paragraph("Close the program. It asks first. (The window's close button closes it at once.)");
      break;
    case Item::QuitNo:
      paragraph("Do not quit: back to the menu. (Esc does the same.)");
      break;
    case Item::QuitYes:
      paragraph("Close the program now. The game in progress is lost; your settings, achievements and statistics are already saved.");
      break;
    case Item::Background: {
      paragraph("What fills the space around the game picture. The picture itself, always in its true 12:7 pixel shape and as large as the window allows, is "
                "never changed or covered, and nothing here changes the game. The choice takes effect at once and is remembered.");
      out.push_back("");
      paragraph(backgroundText(choice_.background));
      break;
    }
    case Item::Preview:
      paragraph("Hides this menu so that the background can be seen in full; any key brings the menu back. The game stays paused.");
      break;
    case Item::Back:
      paragraph("Back to the main page of the menu. (Esc does the same.)");
      break;
  }
  return out;
}

void GameStarter::begin(int presses, bool pressReset)
{
  presses_ = std::max(0, presses);
  pressReset_ = pressReset;
  step_ = 0;
}

// Frame by frame: Select held for 2 frames and let go for 3, once for every step; then 5 frames of waiting; then Reset held for 10 frames.
void GameStarter::apply(bool& select, bool& reset)
{
  if(step_ < 0) return;
  const int pressesEnd = presses_ * (kSelectFrames + kGapFrames);
  if(step_ < pressesEnd) select = (step_ % (kSelectFrames + kGapFrames)) < kSelectFrames;
  else if(pressReset_ && step_ >= pressesEnd + kWaitFrames) reset = true;
  if(++step_ >= framesFor(presses_)) step_ = -1;
}

}  // namespace menu
