// The keyboard: which keys do what, and the state they add up to (Stage D10, DECISIONS.md T-D10-1).
// No window code; the only SDL part is the names of the key codes, so it can be tested on its own.
#pragma once

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_scancode.h>

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace controls {

// What the console sees. Directions, fire, Select and Reset are "held while the key is down"; the two difficulty
// switches are real switches (they flip when their key is pressed and stay where they are).
struct Input {
  bool up = false, down = false, left = false, right = false, fire = false;
  bool select = false, reset = false;
  bool leftDifficultyA = false, rightDifficultyA = false;  // false = B, which is the default for this game (docs\CONTROLS.md)
  bool blackWhite = false;                                 // the Colour / B&W switch: false = Colour (the default)
  bool powerCycle = false;                                 // NEW GAME: the console is switched off and on before this frame (recorded like any input, so a replay does the same)

  std::uint32_t pack() const;                   // all ten switches and the power cycle in one number, to pass between threads
  static Input unpack(std::uint32_t bits);
  bool operator==(const Input& o) const { return pack() == o.pack(); }
};

enum class Action { Up, Down, Left, Right, Fire, Select, Reset, LeftDifficulty, RightDifficulty, TvType };

// Every key that does something in the game window, for the tests and for the F1 list.
struct Binding {
  Action action;
  std::vector<SDL_Scancode> keys;  // positions on the keyboard, so WASD is right on any layout
  const char* keysText;            // as shown in the F1 list
  const char* meaning;
};
const std::vector<Binding>& bindings();

// The first key of an action (used by the replay, which presses real keys).
SDL_Scancode primaryKey(Action action);

// C3: the player chooses the keys. Every action has two places for a key (a scancode, 0 = none); the table is in the order of `Action`.
using KeyTable = std::array<std::array<int, 2>, 10>;
KeyTable defaultKeys();                                  // the keys of the table above: arrow and letter, Space and Z, F2 to F6
std::string keyName(int scancode);                       // "none" for 0, else SDL's name ("Up", "W", "Space", "Keypad 5")
std::string keysText(const KeyTable& keys, Action action);   // "Up, W", "Space", "none"
const char* actionTitle(Action action);                  // as the keys page lists it: "Up", "Fire", "Select (hold)"
bool reservedKey(int scancode);                          // Esc, Enter, F1, F7, F11, 1 to 5 and Delete keep their jobs in the window and cannot be given to an action
// Gives `scancode` to a place of an action. A key an action already has elsewhere changes places with it, so no key does two things and nothing becomes unbound by accident.
// 0 empties the place. A reserved key is refused (false).
bool bindKey(KeyTable& keys, Action action, int slot, int scancode);
std::string keySettingName(Action action, int slot);     // "key_up", "key_up2" ... as settings.ini keeps them
// Reads the keys back from settings.ini: key_* settings, else the old "keyboard" choice (arrows or wasd), else the defaults. Anything unreadable or doubled falls back to the default.
KeyTable keysFromSettings(const std::function<std::string(const std::string&)>& get);

class Keyboard {
public:
  void setKeys(const KeyTable& keys) { keys_ = keys; }
  const KeyTable& keys() const { return keys_; }
  void keyDown(SDL_Scancode key, bool repeat);  // repeat = the key is only being held down
  void keyUp(SDL_Scancode key);
  void releaseAll();  // the window lost focus: no key may stay "held" (the three real switches stay where they are)
  void setSwitches(bool leftA, bool rightA, bool blackWhite);  // where the switches start (remembered from last time)
  void flip(Action action);   // flips a switch (left or right difficulty, TV type) as its key does; any other action does nothing (Stage I14: pad buttons)
  Input input() const;

private:
  bool held(Action action) const;
  std::vector<SDL_Scancode> down_;
  KeyTable keys_ = defaultKeys();
  bool leftA_ = false, rightA_ = false, bw_ = false;
};

// Which names a pad's buttons carry (Stage I14, pad_layout.hpp): a DualShock 4 (or other PlayStation pad), an Xbox pad, or anything else SDL knows as a gamepad.
// DualSense (PlayStation 5) is a PlayStation pad with its own names (Create instead of Share); isPlayStation is true for both.
enum class PadFamily { PlayStation, DualSense, Xbox, Other };
inline bool isPlayStation(PadFamily family) { return family == PadFamily::PlayStation || family == PadFamily::DualSense; }

// The lines of the F1 list: key text and meaning (the keys that are not game controls are included).
struct HelpLine {
  std::string keys, meaning;
};
std::vector<HelpLine> helpLines(const Input& current, const std::string& controller = "none", bool softBlend = false, const KeyTable& keys = defaultKeys(),
                                PadFamily family = PadFamily::PlayStation);

// ---- Gamepad (Stage D11, DECISIONS.md T-D11-1) ----

// The raw readings of one pad: the D-pad and four buttons as pressed or not, the left stick from -32768 to 32767
// (up and left are negative, as in SDL). Buttons are named by SDL's layout: Cross = south, Square = west,
// Options = start, Share = back (SDL's PS4 driver delivers them that way).
struct PadReading {
  bool dpadUp = false, dpadDown = false, dpadLeft = false, dpadRight = false;
  bool cross = false, square = false, options = false, share = false;
  bool circle = false, triangle = false, l1 = false, r1 = false, home = false, touchpad = false, rightStick = false;   // Stage I14 (D-020): not played with, they ask things of the window
  int stickX = 0, stickY = 0;
};

// What a pad does to the console.
struct PadState {
  bool up = false, down = false, left = false, right = false, fire = false, select = false, reset = false;
  bool any() const { return up || down || left || right || fire || select || reset; }
};

// The left stick as one of four directions. A push counts once it passes 50 % of the way and stays counted until it
// falls under 30 %; if both axes are pushed the stronger one wins, and a direction already held is kept unless the
// other axis is clearly stronger (25 %), so a stick resting near 45 degrees does not flicker.
class StickDirection {
public:
  enum class Dir { None, Up, Down, Left, Right };
  Dir update(int x, int y);

private:
  Dir previous_ = Dir::None;
};

PadState padState(const PadReading& reading, StickDirection& stick);
PadState combine(const PadState& a, const PadState& b);  // two pads at once: either one counts
// A pad each in a two-player game (the console has two joystick ports): `states` is what each open pad does, in place order (place 1 first). `turn` is 0 when no two-player game is running
// (every pad counts, as with one pad), else 1 or 2, whose turn it is: with two or more pads only the pad in that place plays; with one pad that pad plays both turns.
PadState padsForTurn(const std::vector<PadState>& states, int turn);
Input merge(const Input& keyboard, const PadState& pad);  // keyboard and pad at once; opposite directions cancel

}  // namespace controls
