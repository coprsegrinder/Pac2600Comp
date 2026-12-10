// Drawing the Escape menu, and the menu screenshot test (Stage I5, T-I5-1). Text is SDL's built-in 8 x 8 pixel debug text, as in the F1 list.
#include "menu_checks.hpp"
#include "rom_choice.hpp"
#include "achievement_driver.hpp"
#include "screen.hpp"
#include "symbols.hpp"

namespace host {

namespace {
constexpr int kTextColumns = 64;  // width of the explanation, in characters
}

// The menu text in capitals, as the other four ports show it (the rows are kept in mixed case for the tests and the explanations).
static std::string upper(std::string text)
{
  for(char& c : text) if(c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
  return text;
}

// The title of the page (Stage I20: one place; the Achievements page also says how many are unlocked).
static std::string pageTitle(const menu::Menu& menu)
{
  switch(menu.page()) {
    case menu::Page::Graphics: return "GRAPHICS OPTIONS";
    case menu::Page::GameOptions: return "GAME OPTIONS";
    case menu::Page::Sound: return "SOUND";
    case menu::Page::Controls: return "CONTROLS";
    case menu::Page::Achievements: return "ACHIEVEMENTS   (" + std::to_string(menu.choice().progress.count()) + " of " + std::to_string(achievements::kCount) + " unlocked)";
    case menu::Page::Statistics: return "STATISTICS";
    case menu::Page::ConfirmQuit: return "QUIT GAME?";
    case menu::Page::ConfirmRestore: return "RESTORE DEFAULTS?";
    case menu::Page::ConfirmNewGame: return "NEW GAME?";
    case menu::Page::Main: break;
  }
  return "PAUSED";
}

// Where the menu box is: the same numbers draw it and find the row under the pointer (C7).
struct BoxLayout { float charSize, lineH, scale, boxW, boxH, x0, y0; };

// The text under the rows. The pages that only choose things have none (the rows say what they do). Text is kept where it carries what the rows cannot: the
// bindings of the device on the Controls and Change bindings pages, the description and progress of the marked achievement, the totals of the Statistics page.
static std::vector<std::string> shownText(const menu::Menu& menu)
{
  switch(menu.page()) {
    case menu::Page::Controls: case menu::Page::Keys: break;
    case menu::Page::Achievements: case menu::Page::Statistics: if(menu.cursor() == menu::Item::Back) return {}; break;
    default: return {};
  }
  return menu.explanation(kTextColumns);
}

// How many lines the longest explanation of the page takes (the marked row of a copy is moved over every row). The box is as high as that for every row, so that
// the rows stay where they are while the mark moves: with the mouse a box that grew and shrank moved the row away from under the pointer.
static std::size_t longestExplanation(const menu::Menu& menu)
{
  menu::Menu probe = menu;
  std::size_t longest = 0;
  for(int row = 0; row < static_cast<int>(menu.rows().size()); ++row)
    if(probe.pointerMove(row)) longest = std::max(longest, shownText(probe).size());
  return std::max(longest, shownText(menu).size());
}

// The keys line at the bottom of the box.
static const char* keysHint(const menu::Menu& menu)
{
  return menu.page() != menu::Page::Main ? "UP/DOWN CHOOSE   LEFT/RIGHT CHANGE   ENTER DO   ESC BACK" : "UP/DOWN CHOOSE   LEFT/RIGHT CHANGE   ENTER DO   ESC RESUME";
}

static BoxLayout boxLayout(SDL_Renderer* renderer, const menu::Menu& menu)
{
  const std::vector<std::string> rows = menu.rows();
  const std::size_t wordLines = longestExplanation(menu);
  BoxLayout l{};
  l.charSize = static_cast<float>(SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
  l.lineH = l.charSize * 1.4f;  // a little air between the lines
  std::size_t widest = std::strlen(keysHint(menu));   // as wide as the longest row, the keys line, or (where there is text under the rows) the text
  for(const std::string& row : rows) widest = std::max(widest, row.size());
  if(wordLines > 0) widest = std::max(widest, static_cast<std::size_t>(kTextColumns));
  const float columns = static_cast<float>(widest) + 4;
  const float lines = static_cast<float>(rows.size() + wordLines + 8);  // title, gaps, keys
  int w = 0, h = 0;
  SDL_GetRenderOutputSize(renderer, &w, &h);
  l.scale = std::max(1.0f, std::floor(static_cast<float>(h) / 480.0f));
  while(l.scale > 1.0f && (columns * l.charSize * l.scale > static_cast<float>(w) * 0.95f || lines * l.lineH * l.scale > static_cast<float>(h) * 0.95f)) l.scale -= 1.0f;
  l.boxW = columns * l.charSize;
  l.boxH = lines * l.lineH;
  l.x0 = (static_cast<float>(w) / l.scale - l.boxW) / 2;
  l.y0 = (static_cast<float>(h) / l.scale - l.boxH) / 2;
  return l;
}

// The row of the list under a point of the window (-1: none). The rows start three lines below the top of the box, one line each; the point is in the
// window's own units, as the mouse events give it.
int menuRowAt(SDL_Renderer* renderer, const menu::Menu& menu, float windowX, float windowY, bool* rightHalf)
{
  if(menu.previewing()) return -1;
  float x = windowX, y = windowY;
  SDL_RenderCoordinatesFromWindow(renderer, windowX, windowY, &x, &y);
  const BoxLayout l = boxLayout(renderer, menu);
  x /= l.scale;
  y /= l.scale;
  const float left = l.x0 + l.charSize, right = l.x0 + l.boxW - l.charSize, top = l.y0 + 3 * l.lineH - l.lineH * 0.2f;
  const int count = static_cast<int>(menu.rows().size());
  if(x < left || x >= right || y < top) return -1;
  const int row = static_cast<int>((y - top) / l.lineH);
  if(row >= count) return -1;
  if(rightHalf) *rightHalf = x >= (left + right) / 2;
  return row;
}

// Check of the hit test with no window: a software renderer on a surface, every row of several pages, the middle of each row's left and right half must
// give that row and that half, and the points above the list, below it and beside the box give none. Returns "" when all is right.
std::string menuRowHitsProblem()
{
  SDL_Surface* surface = SDL_CreateSurface(1280, 960, SDL_PIXELFORMAT_RGBA32);
  if(!surface) return "no surface";
  SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
  if(!renderer) { SDL_DestroySurface(surface); return "no software renderer"; }
  std::string problem;
  menu::Choice choice;
  menu::Menu menu;
  menu.open(choice);
  for(int page = 0; page < 5 && problem.empty(); ++page) {
    const BoxLayout l = boxLayout(renderer, menu);
    const int count = static_cast<int>(menu.rows().size());
    for(int row = 0; row < count && problem.empty(); ++row) {
      for(int half = 0; half < 2 && problem.empty(); ++half) {
        const float x = (l.x0 + l.charSize + (half == 0 ? 0.25f : 0.75f) * (l.boxW - 2 * l.charSize)) * l.scale;
        const float y = (l.y0 + 3 * l.lineH + (static_cast<float>(row) + 0.5f) * l.lineH) * l.scale;
        bool right = false;
        const int got = menuRowAt(renderer, menu, x, y, &right);
        if(got != row || right != (half == 1)) problem = "page " + std::to_string(page) + ", row " + std::to_string(row) + (half ? " right" : " left") + " half: got row " + std::to_string(got);
      }
    }
    for(int row = 0; row < count && problem.empty(); ++row) {   // the box does not move or change its size while the mark moves over the rows
      menu::Menu moved = menu;
      moved.pointerMove(row);
      const BoxLayout m = boxLayout(renderer, moved);
      if(m.y0 != l.y0 || m.boxH != l.boxH || m.scale != l.scale) problem = "page " + std::to_string(page) + ": the box changes when the mark is on row " + std::to_string(row);
    }
    bool right = false;
    const float cx = (l.x0 + l.boxW / 2) * l.scale;
    if(problem.empty() && (menuRowAt(renderer, menu, cx, (l.y0 + l.lineH) * l.scale, &right) != -1 || menuRowAt(renderer, menu, cx, (l.y0 + l.boxH + 5) * l.scale, &right) != -1 ||
                           menuRowAt(renderer, menu, (l.x0 - 5) * l.scale, (l.y0 + 4 * l.lineH) * l.scale, &right) != -1))
      problem = "page " + std::to_string(page) + ": a point outside the rows found a row";
    const menu::Item next[] = {menu::Item::GameOptions, menu::Item::Graphics, menu::Item::SoundOptions, menu::Item::ControlOptions};
    if(page < 4) {   // the next page to look at: back to the main page, then to the row that opens it
      menu.open(choice);
      while(menu.cursor() != next[page]) menu.press(menu::Key::Down);
      menu.press(menu::Key::Enter);
    }
  }
  SDL_DestroyRenderer(renderer);
  SDL_DestroySurface(surface);
  return problem;
}

// Draws the menu: the whole window dimmed, then a box with the title, the rows, the explanation of the marked row and the keys.
void drawMenu(SDL_Renderer* renderer, const menu::Menu& menu)
{
  if(menu.previewing()) {  // Stage I7: only a one-line hint, so the background can be seen in full
    int pw = 0, ph = 0;
    SDL_GetRenderOutputSize(renderer, &pw, &ph);
    const float c = static_cast<float>(SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
    const float s = std::max(1.0f, std::floor(static_cast<float>(ph) / 480.0f));
    const char* hint = "Any key brings the menu back";
    const float hw = (static_cast<float>(std::strlen(hint)) + 2) * c * s;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 200);
    const SDL_FRect strip{(static_cast<float>(pw) - hw) / 2, static_cast<float>(ph) - 3 * c * s, hw, 2 * c * s};
    SDL_RenderFillRect(renderer, &strip);
    SDL_SetRenderScale(renderer, s, s);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderDebugText(renderer, strip.x / s + c, strip.y / s + c * 0.5f, hint);
    SDL_SetRenderScale(renderer, 1.0f, 1.0f);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    return;
  }
  const bool graphicsPage = menu.page() == menu::Page::Graphics;
  const std::vector<std::string> rows = menu.rows();
  const std::vector<std::string> words = shownText(menu);
  const BoxLayout lay = boxLayout(renderer, menu);
  const float charSize = lay.charSize, lineH = lay.lineH, scale = lay.scale, boxW = lay.boxW, boxH = lay.boxH, x0 = lay.x0, y0 = lay.y0;
  int w = 0, h = 0;
  SDL_GetRenderOutputSize(renderer, &w, &h);

  SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
  if(!graphicsPage) {  // the Graphics page leaves the window as it is, so that the background can be judged
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 150);
    SDL_RenderFillRect(renderer, nullptr);  // dims the whole window
  }
  SDL_SetRenderScale(renderer, scale, scale);
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 240);
  const SDL_FRect box{x0, y0, boxW, boxH};
  SDL_RenderFillRect(renderer, &box);
  SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
  SDL_RenderRect(renderer, &box);
  const float x = x0 + 2 * charSize;
  float y = y0 + lineH;
  SDL_RenderDebugText(renderer, x, y, pageTitle(menu).c_str());
  y += 2 * lineH;
  for(const std::string& row : rows) { SDL_RenderDebugText(renderer, x, y, upper(row).c_str()); y += lineH; }
  y += lineH;
  SDL_SetRenderDrawColor(renderer, 190, 230, 255, 255);
  for(const std::string& line : words) { drawSymbolText(renderer, x, y, line); y += lineH; }
  SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
  y = y0 + boxH - 2 * lineH;
  SDL_RenderDebugText(renderer, x, y, keysHint(menu));
  SDL_SetRenderScale(renderer, 1.0f, 1.0f);
  SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

// Stages I14 and I18: the Control options page with a pad listed, saved as <png>.controls.png (a DualShock 4) or <png>.controls_xbox.png (an Xbox pad). The four button symbols must
// be there, each in its own colour.
static bool controlsShot(SDL_Renderer* renderer, menu::Menu& menu, const menu::Choice& now, const std::string& pngPath, std::ofstream& report, bool& symbolsDrawn, bool& saved,
                         controls::PadFamily family = controls::PadFamily::PlayStation)
{
  const bool xbox = family == controls::PadFamily::Xbox;
  menu::Choice pad = now;
  pad.padConnected = true;
  pad.pad = family;
  menu.open(pad);
  for(int i = 0; i < 10 && menu.cursor() != menu::Item::ControlOptions; ++i) menu.press(menu::Key::Down);
  menu.press(menu::Key::Enter);
  for(int i = 0; i < 3 && menu.view() != (xbox ? 1 : 2); ++i) menu.press(menu::Key::Right);  // the Device row: show the pad, whose button symbols are looked for
  drawMenu(renderer, menu);
  SDL_Surface* shot = SDL_RenderReadPixels(renderer, nullptr);
  if(!shot) { report << "result=cannot read window pixels\n"; return false; }
  SDL_Surface* rgb = SDL_ConvertSurface(shot, SDL_PIXELFORMAT_XRGB8888);
  SDL_DestroySurface(shot);
  if(!rgb) return false;
  long long symbolPixels[4] = {0, 0, 0, 0};
  const std::uint32_t psColours[4] = {0x6EAAFF, 0xFF5A5A, 0xF58CD7, 0x64E6A0}, xboxColours[4] = {0x50C850, 0xE64646, 0x4682FF, 0xFAC828};   // Cross, Circle, Square, Triangle; A, B, X, Y (symbols.cpp)
  const std::uint32_t* symbolColours = xbox ? xboxColours : psColours;
  for(int y = 0; y < rgb->h; ++y) {
    const auto* row = reinterpret_cast<const std::uint32_t*>(static_cast<const std::uint8_t*>(rgb->pixels) + y * rgb->pitch);
    for(int x = 0; x < rgb->w; ++x)
      for(int k = 0; k < 4; ++k) if((row[x] & 0x00FFFFFF) == symbolColours[k]) ++symbolPixels[k];
  }
  saved = SDL_SavePNG(rgb, (pngPath + (xbox ? ".controls_xbox.png" : ".controls.png")).c_str());
  SDL_DestroySurface(rgb);
  symbolsDrawn = true;
  for(long long n : symbolPixels) symbolsDrawn = symbolsDrawn && n >= 8;
  report << (xbox ? "xbox_" : "") << "controls_page=" << (menu.page() == menu::Page::Controls ? "yes" : "no") << (xbox ? "\nxbox_symbol_pixels_a_b_x_y=" : "\nsymbol_pixels_cross_circle_square_triangle=") << symbolPixels[0] << ',' << symbolPixels[1]
         << ',' << symbolPixels[2] << ',' << symbolPixels[3] << "\ncontrols_screenshot_saved=" << (saved ? "yes" : "no") << '\n';
  return true;
}

// Stage I20: the Achievements page with some unlocked, saved as <png>.achievements.png, and the notice of an unlock over the game, saved as <png>.notice.png. The page must show
// the [x] marks and the notice must have its yellow frame.
static bool achievementsShot(SDL_Renderer* renderer, menu::Menu& menu, const menu::Choice& now, const std::string& pngPath, std::ofstream& report)
{
  menu::Choice c = now;
  c.progress.unlocked = 0x2c07;   // three scores, two lives and the ghosts
  c.progress.dates[0] = c.progress.dates[1] = c.progress.dates[2] = c.progress.dates[10] = c.progress.dates[11] = c.progress.dates[13] = "2026-10-29";
  menu.open(c);
  for(int i = 0; i < 10 && menu.cursor() != menu::Item::Achievements; ++i) menu.press(menu::Key::Down);
  menu.press(menu::Key::Enter);
  menu.press(menu::Key::Down);
  drawMenu(renderer, menu);
  bool ok = true;
  for(int pass = 0; pass < 2; ++pass) {
    if(pass == 1) drawAchievementNotice(renderer, achievements::definition(7).title);   // over the page: as it appears in the window
    SDL_Surface* shot = SDL_RenderReadPixels(renderer, nullptr);
    SDL_Surface* rgb = shot ? SDL_ConvertSurface(shot, SDL_PIXELFORMAT_XRGB8888) : nullptr;
    if(shot) SDL_DestroySurface(shot);
    if(!rgb) { report << "result=cannot read window pixels\n"; return false; }
    long long yellow = 0;
    for(int y = 0; y < rgb->h; ++y) {
      const auto* row = reinterpret_cast<const std::uint32_t*>(static_cast<const std::uint8_t*>(rgb->pixels) + y * rgb->pitch);
      for(int x = 0; x < rgb->w; ++x) yellow += (row[x] & 0x00FFFFFF) == 0xFFD200;
    }
    const bool saved = SDL_SavePNG(rgb, (pngPath + (pass == 0 ? ".achievements.png" : ".notice.png")).c_str());
    SDL_DestroySurface(rgb);
    report << (pass == 0 ? "achievements_page_yellow_pixels=" : "notice_yellow_pixels=") << yellow << (pass == 0 ? "\nachievements_screenshot_saved=" : "\nnotice_screenshot_saved=") << (saved ? "yes" : "no") << '\n';
    ok = ok && saved && (pass == 0 ? menu.page() == menu::Page::Achievements : yellow > 400);
  }
  return ok;
}

// Stage I21: the Statistics page with some totals, saved as <png>.stats.png. The page must be open and show text (near-white pixels).
static bool statsShot(SDL_Renderer* renderer, menu::Menu& menu, const menu::Choice& now, const std::string& pngPath, std::ofstream& report)
{
  menu::Choice c = now;
  c.totals.games = 12;
  c.totals.playFrames = 60 * 3725;
  c.totals.highScore = 12345;
  c.totals.wafers = 1234;
  c.totals.powerPills = 40;
  c.totals.ghostsEaten = 77;
  c.totals.deaths = 21;
  c.totals.mostLives = 6;
  c.totals.longestGameFrames = 60 * 640;
  menu.open(c);
  for(int i = 0; i < 10 && menu.cursor() != menu::Item::Statistics; ++i) menu.press(menu::Key::Down);
  menu.press(menu::Key::Enter);
  menu.press(menu::Key::Down);
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);   // a clean picture: the page alone, not drawn over the one before
  drawMenu(renderer, menu);
  SDL_Surface* shot = SDL_RenderReadPixels(renderer, nullptr);
  SDL_Surface* rgb = shot ? SDL_ConvertSurface(shot, SDL_PIXELFORMAT_XRGB8888) : nullptr;
  if(shot) SDL_DestroySurface(shot);
  if(!rgb) { report << "result=cannot read window pixels\n"; return false; }
  long long white = 0;
  for(int y = 0; y < rgb->h; ++y) {
    const auto* row = reinterpret_cast<const std::uint32_t*>(static_cast<const std::uint8_t*>(rgb->pixels) + y * rgb->pitch);
    for(int x = 0; x < rgb->w; ++x) white += (row[x] & 0x00FFFFFF) == 0xFFFFFF;
  }
  const bool saved = SDL_SavePNG(rgb, (pngPath + ".stats.png").c_str());
  SDL_DestroySurface(rgb);
  report << "stats_page_white_pixels=" << white << "\nstats_screenshot_saved=" << (saved ? "yes" : "no") << '\n';
  return saved && white > 500 && menu.page() == menu::Page::Statistics;
}

// --menu-shot: 300 frames of the game, the menu opened on the Game row, drawn in the real window, the window's pixels saved. The report counts
// the near-white pixels (the text), which must exist, and the pixels of the dimmed picture behind the box, which must exist too.
bool menuShot(SDL_Renderer* renderer, const std::string& pngPath, const std::string& romPath)
{
  std::ofstream report(pngPath + ".txt");
  std::vector<std::uint8_t> bytes;
  if(!report || !readRomBytes(romPath, bytes)) return false;
  Emulator emulator;
  if(const std::string error = emulator.load(fileNameOf(romPath), bytes); !error.empty()) { report << "result=" << error << '\n'; return false; }
  Screen screen;
  screen.renderer = renderer;
  for(int f = 0; f < 300; ++f) {
    emulator.runFrame();
    if(!screen.show(emulator.colours(), emulator.height())) { report << "result=texture failed\n"; return false; }
  }
  menu::Menu menu;
  menu::Choice now;
  now.game = 3;
  menu.open(now);
  menu.press(menu::Key::Down);
  menu.press(menu::Key::Down);
  menu.press(menu::Key::Enter);  // the Game options page, on the Game row: its explanation is the longest
  drawMenu(renderer, menu);
  SDL_Surface* shot = SDL_RenderReadPixels(renderer, nullptr);
  if(!shot) { report << "result=cannot read window pixels\n"; return false; }
  SDL_Surface* rgb = SDL_ConvertSurface(shot, SDL_PIXELFORMAT_XRGB8888);
  SDL_DestroySurface(shot);
  if(!rgb) return false;
  long long white = 0, other = 0;
  for(int y = 0; y < rgb->h; ++y) {
    const auto* row = reinterpret_cast<const std::uint32_t*>(static_cast<const std::uint8_t*>(rgb->pixels) + y * rgb->pitch);
    for(int x = 0; x < rgb->w; ++x) {
      const std::uint32_t c = row[x] & 0x00FFFFFF;
      if((c >> 16) > 235 && ((c >> 8) & 0xFF) > 235 && (c & 0xFF) > 235) ++white;
      else if(c != 0) ++other;
    }
  }
  const bool saved = SDL_SavePNG(rgb, pngPath.c_str());
  report << "window_pixels=" << rgb->w << 'x' << rgb->h << "\nrows=" << menu.rows().size() << "\nexplanation_lines=" << menu.explanation(kTextColumns).size()
         << "\nnear_white_pixels=" << white << "\nother_non_black_pixels=" << other << "\nscreenshot_saved=" << (saved ? "yes" : "no") << '\n';
  SDL_DestroySurface(rgb);

  // Stage I7: the Graphics options page, drawn over the ambient glow (the window is not dimmed there), saved as <png>.graphics.png.
  menu::Choice glowing = now;
  glowing.background = background::Kind::Glow;
  menu.open(glowing);
  for(int i = 0; i < 3; ++i) menu.press(menu::Key::Down);  // the Graphics row
  menu.press(menu::Key::Enter);
  screen.backgroundKind = glowing.background;
  for(int i = 0; i < 30; ++i) screen.show(emulator.colours(), emulator.height());
  drawMenu(renderer, menu);
  SDL_Surface* shot2 = SDL_RenderReadPixels(renderer, nullptr);
  if(!shot2) { report << "result=cannot read window pixels\n"; return false; }
  SDL_Surface* rgb2 = SDL_ConvertSurface(shot2, SDL_PIXELFORMAT_XRGB8888);
  SDL_DestroySurface(shot2);
  if(!rgb2) return false;
  long long white2 = 0;
  for(int y = 0; y < rgb2->h; ++y) {
    const auto* row = reinterpret_cast<const std::uint32_t*>(static_cast<const std::uint8_t*>(rgb2->pixels) + y * rgb2->pitch);
    for(int x = 0; x < rgb2->w; ++x) {
      const std::uint32_t c = row[x] & 0x00FFFFFF;
      if((c >> 16) > 235 && ((c >> 8) & 0xFF) > 235 && (c & 0xFF) > 235) ++white2;
    }
  }
  const bool saved2 = SDL_SavePNG(rgb2, (pngPath + ".graphics.png").c_str());
  SDL_DestroySurface(rgb2);
  report << "graphics_page=" << (menu.page() == menu::Page::Graphics ? "yes" : "no") << "\ngraphics_near_white_pixels=" << white2
         << "\ngraphics_screenshot_saved=" << (saved2 ? "yes" : "no") << '\n';

  bool symbolsDrawn = false, saved3 = false, xboxDrawn = false, saved4 = false;
  if(!controlsShot(renderer, menu, now, pngPath, report, symbolsDrawn, saved3)) return false;
  if(!controlsShot(renderer, menu, now, pngPath, report, xboxDrawn, saved4, controls::PadFamily::Xbox)) return false;
  const bool onControlsPage = menu.page() == menu::Page::Controls;   // (the Achievements picture below moves the menu to another page)
  const bool achievementsOk = achievementsShot(renderer, menu, now, pngPath, report) && statsShot(renderer, menu, now, pngPath, report);   // (Stages I20 and I21)
  const bool ok = achievementsOk && saved && white > 500 && other > 1000 && onControlsPage && white2 > 300 && saved2 && saved3 && symbolsDrawn && saved4 && xboxDrawn;
  report << "result=" << (ok ? "OK" : "FAIL") << '\n';
  return ok;
}

}  // namespace host
