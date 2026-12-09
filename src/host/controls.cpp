#include "controls.hpp"

#include "pad_layout.hpp"

#include <algorithm>
#include <cstdlib>

namespace controls {

std::uint32_t Input::pack() const
{
  return (up ? 1u : 0) | (down ? 2u : 0) | (left ? 4u : 0) | (right ? 8u : 0) | (fire ? 16u : 0) | (select ? 32u : 0) | (reset ? 64u : 0)
         | (leftDifficultyA ? 128u : 0) | (rightDifficultyA ? 256u : 0) | (blackWhite ? 512u : 0) | (powerCycle ? 1024u : 0);
}

Input Input::unpack(std::uint32_t bits)
{
  Input i;
  i.up = bits & 1u; i.down = bits & 2u; i.left = bits & 4u; i.right = bits & 8u; i.fire = bits & 16u;
  i.select = bits & 32u; i.reset = bits & 64u; i.leftDifficultyA = bits & 128u; i.rightDifficultyA = bits & 256u; i.blackWhite = bits & 512u; i.powerCycle = bits & 1024u;
  return i;
}

const std::vector<Binding>& bindings()
{
  static const std::vector<Binding> table = {
      {Action::Up, {SDL_SCANCODE_UP, SDL_SCANCODE_W}, "Up arrow / W", "Joystick up"},
      {Action::Down, {SDL_SCANCODE_DOWN, SDL_SCANCODE_S}, "Down arrow / S", "Joystick down"},
      {Action::Left, {SDL_SCANCODE_LEFT, SDL_SCANCODE_A}, "Left arrow / A", "Joystick left"},
      {Action::Right, {SDL_SCANCODE_RIGHT, SDL_SCANCODE_D}, "Right arrow / D", "Joystick right"},
      {Action::Fire, {SDL_SCANCODE_SPACE, SDL_SCANCODE_Z}, "Space / Z", "Fire button (starts a game from the title screen)"},
      {Action::Select, {SDL_SCANCODE_F2}, "F2 (hold)", "Game Select: next game variation"},
      {Action::Reset, {SDL_SCANCODE_F3}, "F3 (hold)", "Game Reset: start a new game"},
      {Action::LeftDifficulty, {SDL_SCANCODE_F5}, "F5", "Left difficulty switch A / B"},
      {Action::RightDifficulty, {SDL_SCANCODE_F6}, "F6", "Right difficulty switch A / B"},
      {Action::TvType, {SDL_SCANCODE_F4}, "F4", "TV type switch Colour / B&W"},
  };
  return table;
}

SDL_Scancode primaryKey(Action action)
{
  for(const Binding& b : bindings())
    if(b.action == action) return b.keys.front();
  return SDL_SCANCODE_UNKNOWN;
}

KeyTable defaultKeys()
{
  KeyTable t{};
  for(const Binding& b : bindings()) {
    auto& row = t[static_cast<std::size_t>(b.action)];
    for(std::size_t i = 0; i < b.keys.size() && i < 2; ++i) row[i] = static_cast<int>(b.keys[i]);
  }
  return t;
}

std::string keyName(int scancode)
{
  if(scancode <= 0) return "none";
  const char* name = SDL_GetScancodeName(static_cast<SDL_Scancode>(scancode));
  return name && *name ? name : "none";
}

std::string keysText(const KeyTable& keys, Action action)
{
  const auto& row = keys[static_cast<std::size_t>(action)];
  if(row[0] <= 0 && row[1] <= 0) return "none";
  if(row[1] <= 0) return keyName(row[0]);
  if(row[0] <= 0) return keyName(row[1]);
  return keyName(row[0]) + ", " + keyName(row[1]);
}

const char* actionTitle(Action action)
{
  static const char* const names[] = {"Up", "Down", "Left", "Right", "Fire", "Select (hold)", "Reset (hold)", "Left difficulty", "Right difficulty", "TV type"};
  return names[static_cast<std::size_t>(action)];
}

bool reservedKey(int scancode)
{
  switch(scancode) {
    case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_DELETE:
    case SDL_SCANCODE_F1: case SDL_SCANCODE_F7: case SDL_SCANCODE_F11:
    case SDL_SCANCODE_1: case SDL_SCANCODE_2: case SDL_SCANCODE_3: case SDL_SCANCODE_4: case SDL_SCANCODE_5: return true;
    default: return false;
  }
}

bool bindKey(KeyTable& keys, Action action, int slot, int scancode)
{
  if(slot < 0 || slot > 1) return false;
  if(scancode > 0 && reservedKey(scancode)) return false;
  int& place = keys[static_cast<std::size_t>(action)][static_cast<std::size_t>(slot)];
  if(scancode > 0)
    for(auto& row : keys)
      for(int& other : row)
        if(&other != &place && other == scancode) other = place;   // changes places (the old key of this place, or none)
  place = scancode;
  return true;
}

std::string keySettingName(Action action, int slot)
{
  static const char* const names[] = {"up", "down", "left", "right", "fire", "select", "reset", "left_diff", "right_diff", "tv_type"};
  return std::string("key_") + names[static_cast<std::size_t>(action)] + (slot == 1 ? "2" : "");
}

KeyTable keysFromSettings(const std::function<std::string(const std::string&)>& get)
{
  KeyTable keys = defaultKeys();
  bool any = false;
  for(int a = 0; a < 10; ++a)
    for(int slot = 0; slot < 2; ++slot) if(!get(keySettingName(static_cast<Action>(a), slot)).empty()) any = true;
  if(!any) {   // the old Keyboard choice: only the arrow keys, or only W A S D
    const std::string old = get("keyboard");
    for(int a = 0; a < 4; ++a) {
      if(old == "arrows") keys[static_cast<std::size_t>(a)][1] = 0;
      if(old == "wasd") { keys[static_cast<std::size_t>(a)][0] = keys[static_cast<std::size_t>(a)][1]; keys[static_cast<std::size_t>(a)][1] = 0; }
    }
    return keys;
  }
  KeyTable result{};
  std::vector<int> used;
  for(int a = 0; a < 10; ++a)
    for(int slot = 0; slot < 2; ++slot) {
      const std::string text = get(keySettingName(static_cast<Action>(a), slot));
      int code = keys[static_cast<std::size_t>(a)][static_cast<std::size_t>(slot)];   // not written: the default
      if(!text.empty()) {
        code = 0;
        if(text != "none") { const SDL_Scancode c = SDL_GetScancodeFromName(text.c_str()); code = c == SDL_SCANCODE_UNKNOWN || reservedKey(c) ? -1 : static_cast<int>(c); }
      }
      if(code < 0 || (code > 0 && std::find(used.begin(), used.end(), code) != used.end())) return defaultKeys();   // unreadable or doubled
      if(code > 0) used.push_back(code);
      result[static_cast<std::size_t>(a)][static_cast<std::size_t>(slot)] = code;
    }
  return result;
}

bool Keyboard::held(Action action) const
{
  for(int key : keys_[static_cast<std::size_t>(action)])
    if(key > 0 && std::find(down_.begin(), down_.end(), static_cast<SDL_Scancode>(key)) != down_.end()) return true;
  return false;
}

void Keyboard::keyDown(SDL_Scancode key, bool repeat)
{
  if(repeat) return;  // a key being held down is not a new press
  if(std::find(down_.begin(), down_.end(), key) == down_.end()) down_.push_back(key);
  for(int a = 0; a < 10; ++a)
    for(int k : keys_[static_cast<std::size_t>(a)])
      if(k > 0 && static_cast<SDL_Scancode>(k) == key) { flip(static_cast<Action>(a)); break; }
}

void Keyboard::flip(Action action)
{
  if(action == Action::LeftDifficulty) leftA_ = !leftA_;
  if(action == Action::RightDifficulty) rightA_ = !rightA_;
  if(action == Action::TvType) bw_ = !bw_;
}

void Keyboard::keyUp(SDL_Scancode key)
{
  down_.erase(std::remove(down_.begin(), down_.end(), key), down_.end());
}

void Keyboard::releaseAll() { down_.clear(); }

void Keyboard::setSwitches(bool leftA, bool rightA, bool blackWhite)
{
  leftA_ = leftA;
  rightA_ = rightA;
  bw_ = blackWhite;
}

Input Keyboard::input() const
{
  Input i;
  const bool up = held(Action::Up), down = held(Action::Down), left = held(Action::Left), right = held(Action::Right);
  i.up = up && !down;  // a joystick cannot point both ways: opposite keys cancel
  i.down = down && !up;
  i.left = left && !right;
  i.right = right && !left;
  i.fire = held(Action::Fire);
  i.select = held(Action::Select);
  i.reset = held(Action::Reset);
  i.leftDifficultyA = leftA_;
  i.rightDifficultyA = rightA_;
  i.blackWhite = bw_;
  return i;
}

std::vector<HelpLine> helpLines(const Input& current, const std::string& controller, bool softBlend, const KeyTable& keys, PadFamily family)
{
  std::vector<HelpLine> lines;
  for(const Binding& b : bindings()) {
    std::string meaning = b.meaning;
    if(b.action == Action::LeftDifficulty) meaning += std::string("  [now ") + (current.leftDifficultyA ? "A" : "B") + "]";
    if(b.action == Action::RightDifficulty) meaning += std::string("  [now ") + (current.rightDifficultyA ? "A" : "B") + "]";
    if(b.action == Action::TvType) meaning += std::string("  [now ") + (current.blackWhite ? "B&W" : "Colour") + "]";
    lines.push_back({keysText(keys, b.action), meaning});
  }
  lines.push_back({"Controller", controller});
  for(const HelpLine& l : padLines(family)) lines.push_back(l);
  lines.push_back({"1 / 2 / 3 / 4 / 5", "Picture: Sharp / Fill / TV frame / Game area / Framed"});
  lines.push_back({"F7", std::string("Soft glow: smooths the flicker  [now ") + (softBlend ? "on" : "off") + "]"});
  lines.push_back({"Alt + Enter", "Fullscreen on / off"});
  lines.push_back({"F1", "Show / hide this list"});
  lines.push_back({"Esc", "Menu: pauses the game; games, difficulty, quit"});
  return lines;
}

// ---- Gamepad (Stage D11) ----

StickDirection::Dir StickDirection::update(int x, int y)
{
  constexpr int kPress = 16384;    // 50 % of the way
  constexpr int kRelease = 9830;   // 30 %
  const int ax = std::abs(x), ay = std::abs(y);
  auto strength = [&](Dir d) { return (d == Dir::Left || d == Dir::Right) ? ax : ay; };
  auto otherStrength = [&](Dir d) { return (d == Dir::Left || d == Dir::Right) ? ay : ax; };
  auto pointing = [&](Dir d) {
    switch(d) {
      case Dir::Left: return x < 0;
      case Dir::Right: return x > 0;
      case Dir::Up: return y < 0;
      case Dir::Down: return y > 0;
      default: return false;
    }
  };

  if(previous_ != Dir::None && pointing(previous_) && strength(previous_) >= kRelease
     && otherStrength(previous_) * 4 <= strength(previous_) * 5)
    return previous_;  // still held, and the other axis is not clearly stronger

  if(std::max(ax, ay) < kPress) return previous_ = Dir::None;
  if(ax >= ay) return previous_ = (x < 0 ? Dir::Left : Dir::Right);
  return previous_ = (y < 0 ? Dir::Up : Dir::Down);
}

PadState padState(const PadReading& r, StickDirection& stick)
{
  const StickDirection::Dir d = stick.update(r.stickX, r.stickY);
  PadState p;
  p.up = r.dpadUp || d == StickDirection::Dir::Up;
  p.down = r.dpadDown || d == StickDirection::Dir::Down;
  p.left = r.dpadLeft || d == StickDirection::Dir::Left;
  p.right = r.dpadRight || d == StickDirection::Dir::Right;
  p.fire = r.cross || r.square;
  p.select = r.share;
  p.reset = r.options;
  return p;
}

PadState combine(const PadState& a, const PadState& b)
{
  PadState p;
  p.up = a.up || b.up; p.down = a.down || b.down; p.left = a.left || b.left; p.right = a.right || b.right;
  p.fire = a.fire || b.fire; p.select = a.select || b.select; p.reset = a.reset || b.reset;
  return p;
}

PadState padsForTurn(const std::vector<PadState>& states, int turn)
{
  if(turn >= 1 && turn <= 2 && states.size() >= 2) return states[static_cast<std::size_t>(turn - 1)];
  PadState total;
  for(const PadState& s : states) total = combine(total, s);
  return total;
}

Input merge(const Input& keyboard, const PadState& pad)
{
  Input i = keyboard;
  const bool up = keyboard.up || pad.up, down = keyboard.down || pad.down, left = keyboard.left || pad.left, right = keyboard.right || pad.right;
  i.up = up && !down;  // a joystick cannot point both ways
  i.down = down && !up;
  i.left = left && !right;
  i.right = right && !left;
  i.fire = keyboard.fire || pad.fire;
  i.select = keyboard.select || pad.select;
  i.reset = keyboard.reset || pad.reset;
  return i;  // the three real switches (difficulty, TV type) come from the keyboard only
}

}  // namespace controls
