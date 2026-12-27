#pragma once
// Races, rivals, ownership, unlocks, signature events and saves.
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include "DroubCore.h"
#include "DroubVehicle.h"
#include "DroubWorld.h"
#include "Generated/DroubData.h"

namespace droub {

// ---- Checkpoints. A checkpoint may offer several gates (one per route branch).
struct Gate { Vec3 pos; double heading = 0, halfWidth = 8; };
using Checkpoint = std::vector<Gate>;

// +1 crossed forwards, -1 backwards, 0 not crossed.
inline int crossGate(const Gate& g, const Vec3& from, const Vec3& to) {
  const Vec3 n{std::cos(g.heading), std::sin(g.heading), 0};
  const double a = dot2(from - g.pos, n), b = dot2(to - g.pos, n);
  if ((a < 0) == (b < 0)) return 0;
  const Vec3 hit = from + (to - from) * (a / (a - b));
  if (len2(hit - g.pos) > g.halfWidth || std::abs(hit.z - g.pos.z) > 4) return 0;
  return a < 0 ? 1 : -1;
}

struct Racer { int gates = 0; bool finished = false; double time = 0, toNext = 0; int place = 0; Vec3 last; };

class RaceSession {
 public:
  enum class Phase { Idle, Countdown, Running, Finished, Aborted };
  Phase phase = Phase::Idle;
  double countdown = 0, time = 0, limit = 0;   // limit 0 = none
  int laps = 1, payout = 0;
  bool wrongWay = false, won = false, failed = false;
  std::vector<Racer> racers;                   // 0 = player
  int lastGate = -1;                           // last valid player checkpoint

  // The final checkpoint is the finish line.
  void begin(std::vector<Checkpoint> cps, int lapCount, int reward, const std::vector<Vec3>& starts, double timeLimit = 0) {
    cps_ = std::move(cps); laps = lapCount; limit = timeLimit; reward_ = reward;
    rules_ = Race(static_cast<int>(cps_.size()) * laps - 1, 1);
    racers.assign(starts.size(), {});
    for (size_t i = 0; i < starts.size(); ++i) racers[i].last = starts[i];
    phase = Phase::Countdown; countdown = 3; time = 0; payout = 0; lastGate = -1; wrong_ = 0; placed_ = 0;
    wrongWay = won = failed = false;
  }
  void abort() { if (phase == Phase::Countdown || phase == Phase::Running) { rules_.abort(); phase = Phase::Aborted; } }
  bool roadClosed() const { return phase == Phase::Countdown || phase == Phase::Running; }
  int total() const { return static_cast<int>(cps_.size()) * laps; }
  const Checkpoint& next(int i) const { return cps_[static_cast<size_t>(racers[i].gates) % cps_.size()]; }
  // Safe position after pressing R.
  bool recovery(Gate& out) const { if (lastGate < 0) return false; out = cps_[static_cast<size_t>(lastGate) % cps_.size()][branch_]; return true; }

  // Returns credits paid during this step (non-zero at most once per race).
  int step(double dt, const std::vector<Vec3>& positions, const Vec3& playerVelocity) {
    if (phase == Phase::Countdown) {
      countdown -= dt;
      for (size_t i = 0; i < racers.size(); ++i) racers[i].last = positions[i];
      if (countdown <= 0) { phase = Phase::Running; rules_.start(); }
      return 0;
    }
    if (phase != Phase::Running) return 0;
    time += dt;
    int paid = 0;
    for (size_t i = 0; i < racers.size(); ++i) {
      Racer& r = racers[i];
      if (r.finished) continue;
      const Checkpoint& cp = next(static_cast<int>(i));
      int dir = 0; size_t hitGate = 0; double nearestGate = 1e18;
      for (size_t k = 0; k < cp.size(); ++k) {
        const int c = crossGate(cp[k], r.last, positions[i]);
        if (c) { dir = c; hitGate = k; }
        nearestGate = std::min(nearestGate, len2(cp[k].pos - positions[i]));
      }
      r.toNext = nearestGate;
      r.last = positions[i];
      if (dir <= 0) continue;
      const bool last = r.gates == total() - 1;
      if (i == 0) {
        if (last ? rules_.finish(true) == 0 : !rules_.checkpoint(r.gates)) continue;
        lastGate = r.gates; branch_ = hitGate;
      }
      ++r.gates;
      if (last) {
        r.finished = true; r.time = time; r.place = ++placed_;
        if (i == 0) {
          phase = Phase::Finished;
          won = r.place == 1 && (limit <= 0 || time <= limit);
          failed = limit > 0 && time > limit;
          static constexpr double share[] = {1.0, 0.6, 0.4, 0.2};
          paid = payout = failed ? 0 : static_cast<int>(reward_ * share[std::min(r.place, 4) - 1]);
        }
      }
    }
    if (phase == Phase::Running && limit > 0 && time > limit) { rules_.abort(); phase = Phase::Finished; failed = true; }
    // Wrong way: moving clearly away from the next gate's direction and position.
    const Checkpoint& cp = next(0);
    bool away = len2(playerVelocity) > 4;
    for (const Gate& g : cp) away = away && dot2(playerVelocity, g.pos - positions[0]) < 0 && dot2(playerVelocity, {std::cos(g.heading), std::sin(g.heading), 0}) < 0;
    wrong_ = away ? wrong_ + dt : 0;
    wrongWay = wrong_ > 1.2;
    return paid;
  }
  int position(int who) const {
    if (racers[who].finished) return racers[who].place;
    int p = 1;
    for (int i = 0; i < static_cast<int>(racers.size()); ++i) {
      if (i == who) continue;
      const Racer &a = racers[i], &b = racers[who];
      if (a.finished || a.gates > b.gates || (a.gates == b.gates && a.toNext < b.toNext)) ++p;
    }
    return p;
  }

 private:
  std::vector<Checkpoint> cps_;
  Race rules_{0, 0};
  int reward_ = 0, placed_ = 0;
  size_t branch_ = 0;
  double wrong_ = 0;
};

inline std::vector<Checkpoint> gatesAlong(const Path& p, int count, double halfWidth) {
  std::vector<Checkpoint> v;
  for (int i = 1; i <= count; ++i) {
    const double d = i == count ? p.length() - 6 : p.length() * i / count;
    v.push_back({Gate{p.at(d), p.heading(d), halfWidth}});
  }
  return v;
}

// ---- Rivals use the same VehicleSim as the player: same power, same grip, no teleporting.
struct AiStyle { const char* name; double corner, brakeEarly, lane, pace; };
inline constexpr AiStyle kRivals[] = {{"Samir", 0.80, 1.25, -1.8, 0.93}, {"Lina", 0.88, 1.10, 1.8, 0.97}, {"Moh", 0.94, 1.00, 0.0, 1.00}};

class AiDriver {
 public:
  AiStyle style = kRivals[0];
  double along = 0;
  bool needsReset = false;
  Inputs drive(const VehicleSim& car, const Path& path, const std::vector<Vec3>& others, double wetness, double dt) {
    along = path.project(car.pos, nullptr, along, 60);
    const double v = std::max(0.0, car.vLong);
    // Move over when a slower car is right ahead.
    double wantLane = style.lane;
    double gapLimit = 1e9;
    for (const Vec3& o : others) {
      const Vec3 d = o - car.pos;
      const double ahead = dot2(d, car.forward()), side = dot2(d, car.right());
      if (ahead > 1 && ahead < 8 + v * 0.9 && std::abs(side) < 2.4) {
        wantLane += side > 0 ? -3.0 : 3.0;
        if (std::abs(side) < 1.6 && ahead < 5 + v * 0.35) gapLimit = std::max(3.0, v - 3);
      }
    }
    lane_ += std::clamp(std::clamp(wantLane, -3.6, 3.6) - lane_, -2.0 * dt, 2.0 * dt);
    const double look = 7 + v * 0.55;
    const double h = path.heading(along + look);
    const Vec3 aim = path.at(along + look) + Vec3{-std::sin(h), std::cos(h), 0} * lane_;
    const Vec3 d = aim - car.pos;
    const double err = wrapAngle(std::atan2(d.y, d.x) - car.yaw - std::atan2(car.vLat, std::max(3.0, v)) * 0.4);
    Inputs in;
    const double wantAngle = std::atan2(2 * car.spec().wheelbase * std::sin(err), std::max(4.0, len2(d)));
    in.steer = std::clamp(wantAngle * (1.1 + v * v * 0.0016) / car.steerLimit(), -1.0, 1.0);
    // Highest speed that still allows braking for every bend ahead.
    const double mu = car.spec().grip * surfaceGrip(Surface::Asphalt, wetness, 0) * style.corner;
    double target = 70 * style.pace;
    for (double a = 5; a < 30 + v * v / (mu * 9.81) ; a += 10) {
      const double turn = std::abs(wrapAngle(path.heading(along + a + 9) - path.heading(along + a - 9))) / 18;
      const double corner = std::sqrt(mu * 9.81 * 0.85 / std::max(1e-4, turn));
      target = std::min(target, std::sqrt(corner * corner + 2 * mu * 9.81 * 0.7 * std::max(0.0, a / style.brakeEarly - 5)));
    }
    target = std::min(target, gapLimit);
    in.throttle = clamp01((target - v) * 0.5) * style.pace;
    in.brake = clamp01((v - target - 0.5) * 0.35);
    if (along > path.length() - 8) { in.throttle = 0; in.brake = 0.7; }
    stuck_ = v < 1 && in.throttle > 0.3 ? stuck_ + dt : 0;
    needsReset = stuck_ > 5;               // the game puts it back where it stands, with no gain
    if (needsReset) stuck_ = 0;
    return in;
  }
  void reset(double at) { along = at; lane_ = style.lane; stuck_ = 0; needsReset = false; }
 private:
  double lane_ = 0, stuck_ = 0;
};

// ---- Packs. Prices are integer US cents.
struct Product { const char* sku; const char* nameAr; int cents; };
inline constexpr Product kMapPack{"DZ_MAP_FULL", "خريطة الجزائر كاملة", 50};
inline constexpr Product kCarPack{"DZ_CARS", "باك السيارات الجزائرية", 50};

struct Ownership {
  bool map = false, cars = false;
  bool wilayaOpen(int code) const { return code == 10 || (map && code >= 1 && code <= 69); }
  int wilayaCount() const { int n = 0; for (const WilayaInfo& w : kWilayas) n += wilayaOpen(w.code); return n; }
  int selectableCars() const { int n = 0; for (const VehicleSpec& v : kVehicles) n += v.code[0] == 'F' || cars; return n; }
};

// Test catalogue: no money, no network. A real storefront implements the same three calls.
class TestStore {
 public:
  Ownership owned;
  int chargedCents = 0;
  bool purchase(const std::string& sku, bool confirmed) {
    bool* slot = sku == kMapPack.sku ? &owned.map : sku == kCarPack.sku ? &owned.cars : nullptr;
    if (!slot || !confirmed || *slot) return false;
    *slot = true;
    chargedCents += sku == kMapPack.sku ? kMapPack.cents : kCarPack.cents;
    return true;
  }
  Ownership restore() const { return owned; }
};

inline const VehicleSpec* findVehicle(const std::string& code) {
  for (const VehicleSpec& v : kVehicles) if (code == v.code) return &v;
  return nullptr;
}

// ---- Save, version 2. Reads version 1 files written by droub::Save.
struct Profile {
  std::string car = "F01", weather = "clear";
  int credits = 0, reputation = 0;
  double minutes = 18 * 60, wetness = 0;
  bool hasPosition = false, engineOn = false;
  Vec3 pos; double yaw = 0;
  std::set<std::string> eventsWon, viewpoints;
  int coupeStage = 0;                                   // 0 unknown, 1 found, 2..4 repairs, 4 = done
  bool flashHintShown = false;
  std::map<std::string, std::string> setup;             // "F01.engine" -> "2"
  std::map<std::string, double> records;                // event id -> best seconds
  std::map<std::string, std::string> unknown;           // keys from newer versions survive

  bool earned(const VehicleSpec& v) const {
    const std::string u = v.unlock;
    if (u == "starter") return true;
    if (u.rfind("event:", 0) == 0) return eventsWon.count(u.substr(6)) > 0;
    if (u == "coupe") return coupeStage >= 4;
    if (u == "viewpoints:3") return viewpoints.size() >= 3;
    return false;
  }
  bool available(const VehicleSpec& v, const Ownership& o) const { return v.code[0] == 'P' ? o.cars : earned(v); }
  int availableCount(const Ownership& o) const { int n = 0; for (const VehicleSpec& v : kVehicles) n += available(v, o); return n; }

  static uint32_t checksum(const std::string& s) { uint32_t h = 2166136261u; for (unsigned char ch : s) { h ^= ch; h *= 16777619u; } return h; }
  std::string toText() const {
    std::ostringstream o;
    o.precision(10);
    o << "car=" << car << "\nweather=" << weather << "\ncredits=" << credits << "\nreputation=" << reputation
      << "\nminutes=" << minutes << "\nwetness=" << wetness << "\nengine=" << engineOn
      << "\ncoupe=" << coupeStage << "\nflashhint=" << flashHintShown << '\n';
    if (hasPosition) o << "pos=" << pos.x << ' ' << pos.y << ' ' << pos.z << ' ' << yaw << '\n';
    for (const auto& e : eventsWon) o << "won." << e << "=1\n";
    for (const auto& e : viewpoints) o << "view." << e << "=1\n";
    for (const auto& e : setup) o << "setup." << e.first << '=' << e.second << '\n';
    for (const auto& e : records) o << "record." << e.first << '=' << e.second << '\n';
    for (const auto& e : unknown) o << e.first << '=' << e.second << '\n';
    const std::string body = o.str();
    return "DROUB2 " + std::to_string(checksum(body)) + "\n" + body;
  }
  bool fromText(const std::string& text) {
    Profile p;
    if (text.rfind("DROUB2 ", 0) != 0) {                // version 1: "car weather credits minutes"
      std::istringstream f(text);
      int m = 0;
      if (!(f >> p.car >> p.weather >> p.credits >> m) || !findVehicle(p.car)) return false;
      p.minutes = m;
      *this = p;
      return true;
    }
    const size_t nl = text.find('\n');
    if (nl == std::string::npos) return false;
    const std::string body = text.substr(nl + 1);
    if (std::strtoul(text.c_str() + 7, nullptr, 10) != checksum(body)) return false;
    std::istringstream lines(body);
    for (std::string l; std::getline(lines, l);) {
      const size_t eq = l.find('=');
      if (eq == std::string::npos) continue;
      const std::string key = l.substr(0, eq), val = l.substr(eq + 1);
      const double num = std::strtod(val.c_str(), nullptr);
      const size_t dotAt = key.find('.');
      const std::string group = key.substr(0, dotAt), rest = dotAt == std::string::npos ? "" : key.substr(dotAt + 1);
      if (key == "car") p.car = val;
      else if (key == "weather") p.weather = val;
      else if (key == "credits") p.credits = static_cast<int>(num);
      else if (key == "reputation") p.reputation = static_cast<int>(num);
      else if (key == "minutes") p.minutes = num;
      else if (key == "wetness") p.wetness = num;
      else if (key == "engine") p.engineOn = num != 0;
      else if (key == "coupe") p.coupeStage = static_cast<int>(num);
      else if (key == "flashhint") p.flashHintShown = num != 0;
      else if (key == "pos") { std::istringstream v(val); p.hasPosition = static_cast<bool>(v >> p.pos.x >> p.pos.y >> p.pos.z >> p.yaw); }
      else if (group == "won" && !rest.empty()) p.eventsWon.insert(rest);
      else if (group == "view" && !rest.empty()) p.viewpoints.insert(rest);
      else if (group == "setup" && !rest.empty()) p.setup[rest] = val;
      else if (group == "record" && !rest.empty()) p.records[rest] = num;
      else p.unknown[key] = val;
    }
    *this = p;
    return true;
  }
  // Car to drive now. The preferred car stays saved while its pack is missing.
  const VehicleSpec& usableCar(const Ownership& o) const {
    const VehicleSpec* v = findVehicle(car);
    return v && available(*v, o) ? *v : *findVehicle("F01");
  }
};

inline bool readFile(const std::string& path, std::string& out) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  std::ostringstream s; s << f.rdbuf(); out = s.str();
  return true;
}
// Writes a new file, keeps the previous one as .bak, then swaps. An interrupted save loses nothing.
inline bool saveProfile(const Profile& p, const std::string& path) {
  { std::ofstream f(path + ".new", std::ios::binary | std::ios::trunc); f << p.toText(); if (!f.flush()) return false; }
  std::string old; Profile probe;
  if (readFile(path, old) && probe.fromText(old)) { std::remove((path + ".bak").c_str()); std::rename(path.c_str(), (path + ".bak").c_str()); }
  else std::remove(path.c_str());
  return std::rename((path + ".new").c_str(), path.c_str()) == 0;
}
inline bool loadProfile(Profile& p, const std::string& path) {
  std::string t;
  for (const char* ext : {"", ".new", ".bak"}) if (readFile(path + ext, t) && p.fromText(t)) return true;
  return false;
}

// ---- Two Flashes: two quick high beam taps while stopped near a parked rival at night.
struct TwoFlashes {
  double sinceFirst = 1e9;
  bool step(double dt, bool tapped, bool night, double speed, double distance) {
    sinceFirst += dt;
    if (!tapped || !night || speed * 3.6 >= 5 || distance > 25) return false;
    if (sinceFirst < 1.5) { sinceFirst = 1e9; return true; }
    sinceFirst = 0;
    return false;
  }
};

// ---- Beat the Sunrise: GO at 05:00, arrive before 06:00.
inline double sunriseLimitSeconds(const WorldClock& c) { return 60.0 * 60.0 / c.gameSecondsPerSecond(); }

}  // namespace droub
