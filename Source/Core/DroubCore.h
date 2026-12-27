#pragma once
// Engine-independent driving and race rules (SI units).
#include <fstream>
#include <string>
#include <algorithm>

namespace droub {

struct Car {
  bool engineOn = false;
  double speed = 0;                       // m/s, never negative
  void toggleIgnition() { engineOn = !engineOn; }
  void step(double dt, double throttle, double brake, bool wet) {
    double grip = wet ? 0.6 : 1.0;
    double drive = engineOn ? 4.0 * std::clamp(throttle, 0.0, 1.0) * grip : 0.0;
    double stop = 9.0 * std::clamp(brake, 0.0, 1.0) * grip;
    double drag = 0.15 + 0.0004 * speed * speed;
    speed = std::max(0.0, speed + (drive - stop - drag) * dt);
  }
};

inline bool canEnterEvent(bool inZone, double speed, bool pressedE) {
  return inZone && pressedE && speed * 3.6 < 5.0;
}

class Race {
 public:
  Race(int checkpoints, int reward) : count_(checkpoints), reward_(reward) {}
  void start() { next_ = 0; running_ = true; }
  void abort() { running_ = false; }
  bool running() const { return running_; }
  bool checkpoint(int i) {
    if (!running_ || i != next_ || next_ >= count_) return false;
    ++next_;
    return true;
  }
  // Returns the credits paid: only once, forwards, with every checkpoint.
  int finish(bool forward) {
    if (!running_ || !forward || next_ != count_) return 0;
    running_ = false;
    return reward_;
  }
 private:
  int count_, reward_, next_ = 0;
  bool running_ = false;
};

struct Save {
  std::string car = "F01", weather = "clear";
  int credits = 0, minutes = 18 * 60;
  bool write(const std::string& path) const {
    std::ofstream f(path);
    f << car << ' ' << weather << ' ' << credits << ' ' << minutes << '\n';
    return static_cast<bool>(f.flush());
  }
  bool read(const std::string& path) {
    std::ifstream f(path);
    Save s;
    if (!(f >> s.car >> s.weather >> s.credits >> s.minutes)) return false;
    *this = s;
    return true;
  }
};

}  // namespace droub
