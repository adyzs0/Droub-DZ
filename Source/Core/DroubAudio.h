#pragma once
// Original procedural engine, turbo, tyre and wind sound. No samples needed.
#include <atomic>
#include "DroubTypes.h"

namespace droub {

struct AudioParams { std::atomic<float> rpm{0}, load{0}, turbo{0}, skid{0}, wind{0}, muffle{0}, starter{0}; std::atomic<int> cylinders{4}; std::atomic<bool> blow{false}; };

class CarSynth {
 public:
  AudioParams p;
  void render(float* out, int frames, int sampleRate) {
    const double dt = 1.0 / sampleRate;
    for (int i = 0; i < frames; ++i) {
      rpm_ += (p.rpm - rpm_) * 0.0008; load_ += (p.load - load_) * 0.001; skid_ += (p.skid - skid_) * 0.0008;
      const double fire = rpm_ / 60.0 * p.cylinders / 2.0;
      phase_ = std::fmod(phase_ + fire * dt, 2.0);
      whistle_ = std::fmod(whistle_ + (2500 + 5200 * p.turbo) * dt, 1.0);
      const double tau = 6.2831853;
      double e = 0;
      for (int h = 1; h <= 6; ++h) e += std::sin(tau * phase_ * h * 0.5) / (h * (1.5 - 0.6 * load_));
      const double n = noise();
      e += n * 0.25 * load_;
      e *= clamp01(rpm_ / 500) * (0.10 + 0.20 * load_);
      if (p.blow.exchange(false)) blow_ = 1;
      blow_ *= 0.99985;
      hiss_ += (n - hiss_) * 0.35;
      e += std::sin(tau * whistle_) * 0.02 * p.turbo * load_ + (n - hiss_) * 0.10 * blow_;
      squeal_ = std::fmod(squeal_ + (780 + 60 * hiss_) * dt, 1.0);
      e += (std::sin(tau * squeal_) * 0.05 + n * 0.04) * std::min(1.0, skid_);
      wind_ += (n - wind_) * 0.03;
      e += wind_ * 0.5 * p.wind;
      e += (std::fmod(phase_ * 3, 1.0) - 0.5) * 0.12 * p.starter;
      const double cut = 0.55 - 0.46 * p.muffle;
      low_ += (e - low_) * cut;
      out[i] = static_cast<float>(std::tanh(low_));
    }
  }
 private:
  double noise() { seed_ = seed_ * 1664525u + 1013904223u; return static_cast<double>(seed_ >> 8) / 8388608.0 - 1.0; }
  uint32_t seed_ = 12345;
  double rpm_ = 0, load_ = 0, skid_ = 0, phase_ = 0, whistle_ = 0, squeal_ = 0, blow_ = 0, hiss_ = 0, wind_ = 0, low_ = 0;
};

}  // namespace droub
