// S3: the Sound page's Output filter, the same three choices in all five Pac-Man ports.
//   Off:  the sound as it is.
//   Soft: a gentle low-pass at 8 kHz (2nd-order Butterworth) takes the hard edge off the treble.
//   Warm: a 5 kHz low-pass and a 140 Hz high-pass: the cut top and thin bottom of a small television speaker (the numbers are choices, not measurements).
// The filters run all the time, whichever is chosen, so that choosing one starts from settled filters. Nothing here knows SDL.
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace outfilter {

enum Mode { kOff = 0, kSoft = 1, kWarm = 2 };

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set(bool highpass, double hz, double rate) {
        const double w = 2.0 * 3.14159265358979323846 * hz / rate, cs = std::cos(w), alpha = std::sin(w) / (2.0 * 0.70710678), a0 = 1.0 + alpha;
        b0 = (highpass ? 1.0 + cs : 1.0 - cs) / 2.0 / a0;
        b1 = (highpass ? -(1.0 + cs) : 1.0 - cs) / a0;
        b2 = b0;
        a1 = -2.0 * cs / a0;
        a2 = (1.0 - alpha) / a0;
        z1 = z2 = 0;
    }
    double run(double x) {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

class Filter {   // one channel
public:
    explicit Filter(int rate = 48000) { set_rate(rate); }
    void set_rate(int rate) {
        soft_.set(false, 8000.0, rate);
        low_.set(false, 5000.0, rate);
        high_.set(true, 140.0, rate);
    }
    // In place.
    void process(std::int16_t* samples, std::size_t count, int mode, std::size_t stride = 1) {   // `count` samples, every `stride`th one
        for (std::size_t i = 0; i < count * stride; i += stride) {
            const double x = samples[i], soft = soft_.run(x), warm = high_.run(low_.run(x));
            if (mode == kSoft || mode == kWarm) {
                const double y = std::floor((mode == kSoft ? soft : warm) + 0.5);
                samples[i] = (std::int16_t)(y > 32767.0 ? 32767.0 : y < -32768.0 ? -32768.0 : y);
            }
        }
    }

private:
    Biquad soft_, low_, high_;
};

} // namespace outfilter
