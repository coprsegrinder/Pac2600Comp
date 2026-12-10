// G7: the chime of an achievement: C6, E6, G6, C7, 80 ms each with a quick attack and a decay, the last one ringing on, 0.44 s in all (the same chime in all five ports).
// Louder here than in the other ports: the 2600's own sound covers a quieter one. Mixed into the game's sound before the volume and the mute, so that both apply to it. Starting it again starts it from the beginning. No window code.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

class Chime {
public:
  void setRate(int rate) {
    rate_ = rate;
    note_ = static_cast<std::size_t>(rate * 0.08);
    length_ = 4 * note_ + static_cast<std::size_t>(rate * 0.12);
    at_ = length_;
  }
  void start() { at_ = 0; }
  bool sounding() const { return at_ < length_; }
  std::size_t length() const { return length_; }
  // Adds what comes next to `pairs` sample pairs (left and right interleaved), held inside the 16 bits.
  void mix(std::int16_t* stereo, std::size_t pairs) {
    static constexpr double kHz[4] = {1046.50, 1318.51, 1567.98, 2093.00};
    constexpr double kPi = 3.14159265358979323846;
    const double attack = 0.004 * rate_;
    for(std::size_t i = 0; i < pairs && at_ < length_; ++i, ++at_) {
      const std::size_t k = std::min<std::size_t>(at_ / note_, 3);
      const double local = static_cast<double>(at_ - k * note_);
      const double envelope = (local < attack ? local / attack : 1.0) * std::exp(-local / ((k == 3 ? 0.07 : 0.045) * rate_));
      const double v = std::floor(0.55 * 32767.0 * envelope * std::sin(2.0 * kPi * kHz[k] * static_cast<double>(at_) / rate_) + 0.5);
      for(std::size_t c = 0; c < 2; ++c) stereo[2 * i + c] = static_cast<std::int16_t>(std::clamp(stereo[2 * i + c] + v, -32768.0, 32767.0));
    }
  }

private:
  int rate_ = 31440;
  std::size_t note_ = 0, length_ = 0, at_ = 0;
};
