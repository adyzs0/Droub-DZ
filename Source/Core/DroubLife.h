#pragma once
// Everyday rules: money, garage, plates, shops, leaving the car, indicators, the first delivery and the save.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include "DroubRules.h"

namespace droub {

inline const VehicleSpec* findCar(const std::string& code) { return findVehicle(code); }

// ---- Earned dinars. Every movement has its own id, so repeating a click, a save or a load never pays or charges twice.
class Wallet {
 public:
  std::map<std::string, int> receipts;
  int balance() const { int b = 0; for (const auto& r : receipts) b += r.second; return b; }
  bool done(const std::string& id) const { return receipts.count(id) > 0; }
  bool apply(const std::string& id, int amount) {
    if (id.empty() || done(id) || balance() + amount < 0) return false;
    receipts[id] = amount;
    return true;
  }
};

// ---- Plates: serial, category and year, wilaya. Invented numbers, unique across every vehicle in the world.
class PlateOffice {
 public:
  std::map<std::string, std::string> byVehicle;           // vehicle id -> plate, never changed afterwards
  std::string plateFor(const std::string& vehicleId, int year) {
    const auto it = byVehicle.find(vehicleId);
    if (it != byVehicle.end()) return it->second;
    uint32_t h = 2166136261u;
    for (unsigned char c : vehicleId) { h ^= c; h *= 16777619u; }
    for (;; h = h * 1664525u + 1013904223u) {
      char b[24];
      std::snprintf(b, sizeof b, "%05u 1%02d 16", 10000 + h / 7 % 90000, year % 100);
      if (used_.insert(b).second) return byVehicle[vehicleId] = b;
    }
  }
  bool restore(const std::string& vehicleId, const std::string& plate) {
    if (byVehicle.count(vehicleId) || !used_.insert(plate).second) return false;
    byVehicle[vehicleId] = plate;
    return true;
  }
  void release(const std::string& vehicleId) { const auto it = byVehicle.find(vehicleId); if (it != byVehicle.end()) { used_.erase(it->second); byVehicle.erase(it); } }
 private:
  std::set<std::string> used_;
};

// ---- What the player carries. Bread and boxes take space.
struct Goods { const char* id; const char* nameAr; int price, space; };
inline constexpr Goods kBakeryGoods[] = {{"baguette", "خبز", 15, 1}, {"matlouh", "مطلوع", 40, 1}, {"croissant", "كرواسون", 50, 1}, {"water", "قارورة ماء", 40, 1}};
inline constexpr Goods kFamilyOrder{"family_bread", "خبز العايلة (مخلّص)", 0, 4};
inline const Goods* findGoods(const std::string& id) {
  for (const Goods& g : kBakeryGoods) if (id == g.id) return &g;
  return id == kFamilyOrder.id ? &kFamilyOrder : nullptr;
}
struct Bag {
  std::map<std::string, int> items;
  int room = 8;
  int used() const { int n = 0; for (const auto& i : items) { const Goods* g = findGoods(i.first); n += i.second * (g ? g->space : 1); } return n; }
  int count(const std::string& id) const { const auto i = items.find(id); return i == items.end() ? 0 : i->second; }
  bool add(const std::string& id, int n) { const Goods* g = findGoods(id); if (!g || n < 1 || used() + n * g->space > room) return false; items[id] += n; return true; }
  bool take(const std::string& id, int n) { if (n < 1 || count(id) < n) return false; if (!(items[id] -= n)) items.erase(id); return true; }
};

enum class Buy { Done, NotConfirmed, NoMoney, NoRoom, NoStock, Closed, Repeated };
struct Shop {
  std::map<std::string, int> stock;
  double opens = 6 * 60, closes = 21 * 60;                // minutes of the day
  bool open(double minutes) const { return minutes >= opens && minutes < closes; }
  // Money, stock and bag change together or not at all.
  Buy buy(Wallet& w, Bag& bag, const std::string& id, int n, const std::string& receipt, bool confirmed, double minutes) {
    const Goods* g = findGoods(id);
    if (!confirmed) return Buy::NotConfirmed;
    if (!open(minutes)) return Buy::Closed;
    if (w.done(receipt)) return Buy::Repeated;
    if (!g || n < 1 || stock[id] < n) return Buy::NoStock;
    if (bag.used() + n * g->space > bag.room) return Buy::NoRoom;
    if (!w.apply(receipt, -n * g->price)) return Buy::NoMoney;
    stock[id] -= n; bag.add(id, n);
    return Buy::Done;
  }
};
inline Shop newBakery() { Shop s; s.stock = {{"baguette", 60}, {"matlouh", 30}, {"croissant", 20}, {"water", 24}}; return s; }

// ---- Getting out of the car
enum class ExitResult { Left, Right, Moving, Unstable, Blocked };
inline ExitResult tryExit(double speed, int wheelsDown, double roll, bool leftClear, bool rightClear) {
  if (speed > 0.5) return ExitResult::Moving;
  if (wheelsDown < 3 || std::abs(roll) > 0.35) return ExitResult::Unstable;
  return leftClear ? ExitResult::Left : rightClear ? ExitResult::Right : ExitResult::Blocked;
}
inline const char* exitMessageAr(ExitResult r) {
  return r == ExitResult::Moving ? "احبس الطوموبيل قبل ما تهبط" : r == ExitResult::Unstable ? "الطوموبيل ماهيش ثابتة" : r == ExitResult::Blocked ? "ما كاش بلاصة باش تهبط من هاذ الجهة" : "";
}

// ---- Turn signals. Works with the ignition off; hazards win over both sides.
class Indicators {
 public:
  bool hazards = false;
  int side() const { return hazards ? 0 : side_; }        // -1 left, +1 right
  bool lit(int s) const { return (hazards || side_ == s) && phase_ < 0.36; }
  bool ticked = false;                                    // true on the frame a relay click is heard
  void press(int s) { if (side_ == s) { cancel(); return; } side_ = s; flashes_ = 0; held_ = 0; down_ = true; turned_ = false; phase_ = 0; ticked = true; }
  void release() { down_ = false; }
  void toggleHazards() { hazards = !hazards; if (hazards) cancel(); phase_ = 0; }
  void cancel() { side_ = 0; down_ = false; full_ = false; }
  void step(double dt, double steer, double yawChange) {
    ticked = false;
    if (!hazards && !side_) { full_ = false; return; }
    if (down_ && (held_ += dt) > 0.35) full_ = true;
    const double before = phase_;
    phase_ += dt;
    if (before < 0.36 && phase_ >= 0.36) ticked = true;
    if (phase_ >= 0.72) { phase_ -= 0.72; ticked = true; if (!hazards && ++flashes_ >= 3 && !full_ && !down_) { cancel(); return; } }
    if (hazards || !full_) { angle_ = 0; return; }
    angle_ += yawChange * side_;
    if (angle_ > 0.7) turned_ = true;                     // about 40 degrees: a real turn, not a correction
    if (turned_ && std::abs(steer) < 0.08) { cancel(); angle_ = 0; turned_ = false; }
  }
 private:
  int side_ = 0, flashes_ = 0;
  double phase_ = 0, held_ = 0, angle_ = 0;
  bool down_ = false, full_ = false, turned_ = false;
};

// ---- Chapter 01, "الخبز يبرد!"
class BreadRun {
 public:
  enum class Stage { Offered, GoToBakery, CarryToCar, Drive, CarryToDoor, Done };
  Stage stage = Stage::Offered;
  int run = 1;                                            // a replay gets a new number, so each run pays once
  double minutes = 0, condition = 1, fuelCost = 0;
  struct Bill { int gross = 0, fuel = 0, net = 0; bool late = false; } bill;
  static constexpr double kLimit = 60;                    // game minutes

  bool active() const { return stage != Stage::Offered && stage != Stage::Done; }
  void accept() { if (stage == Stage::Done) ++run; if (!active()) { stage = Stage::GoToBakery; minutes = 0; condition = 1; fuelCost = 0; bill = {}; } }
  // Stopping never costs anything and never blocks a new try.
  void abandon(Bag& hands, Bag& boot) { hands.take(kFamilyOrder.id, hands.count(kFamilyOrder.id)); boot.take(kFamilyOrder.id, boot.count(kFamilyOrder.id)); if (active()) { stage = Stage::Offered; ++run; } }
  bool collect(Bag& hands) { if (stage != Stage::GoToBakery || !hands.add(kFamilyOrder.id, 1)) return false; stage = Stage::CarryToCar; return true; }
  bool load(Bag& hands, Bag& boot) { if (stage != Stage::CarryToCar || !boot.add(kFamilyOrder.id, 1)) return false; hands.take(kFamilyOrder.id, 1); stage = Stage::Drive; return true; }
  bool unload(Bag& hands, Bag& boot) { if (stage != Stage::Drive || !hands.add(kFamilyOrder.id, 1)) return false; boot.take(kFamilyOrder.id, 1); stage = Stage::CarryToDoor; return true; }
  void step(double gameMinutes, double metres, double accel, double impact) {
    if (!active()) return;
    minutes += gameMinutes;
    if (stage != Stage::Drive) return;
    fuelCost += metres * 0.03;              // about 30 DZD per km
    condition = clamp01(condition - std::max(0.0, std::abs(accel) - 4.5) * gameMinutes * 0.02 - std::max(0.0, impact - 1.5) * 0.04);
  }
  bool deliver(Bag& hands, Wallet& w) {
    if (stage != Stage::CarryToDoor || !hands.take(kFamilyOrder.id, 1)) return false;
    bill.late = minutes > kLimit;
    bill.gross = static_cast<int>((bill.late ? 1800 : 2600) + 1000 * condition);
    bill.fuel = static_cast<int>(std::ceil(fuelCost)); bill.net = bill.gross - bill.fuel;
    w.apply("job.bread." + std::to_string(run), bill.net);
    stage = Stage::Done;
    return true;
  }
};

// ---- Garage
struct OwnedCar { std::string vehicleId; double km = 0, fuel = 0.6, damage = 0; int restored = 0; int paint = 0; };
enum class CarDeal { Done, AlreadyOwned, NotOwned, NoMoney, LastCar, NotConfirmed, InUse };

namespace legacy {
// Saves from 0.1.0: version 1 "car weather credits minutes", version 2 "DROUB2 checksum" with key=value lines.
struct Old {
  std::string car = "F01"; int credits = 0; double minutes = 18 * 60;
  int coupe = 0; std::set<std::string> won, views; std::map<std::string, std::string> setup; std::map<std::string, std::string> all;
};
inline uint32_t checksum(const std::string& s) { uint32_t h = 2166136261u; for (unsigned char ch : s) { h ^= ch; h *= 16777619u; } return h; }
inline bool readLines(const std::string& text, const char* mark, std::map<std::string, std::string>& out) {
  const std::string m = std::string(mark) + " ";
  const size_t nl = text.find('\n');
  if (text.rfind(m, 0) != 0 || nl == std::string::npos) return false;
  const std::string body = text.substr(nl + 1);
  if (std::strtoul(text.c_str() + m.size(), nullptr, 10) != checksum(body)) return false;
  std::istringstream lines(body);
  for (std::string l; std::getline(lines, l);) { const size_t eq = l.find('='); if (eq != std::string::npos) out[l.substr(0, eq)] = l.substr(eq + 1); }
  return true;
}
inline bool read(const std::string& text, Old& o) {
  Old p;
  if (text.rfind("DROUB", 0) != 0) {
    std::istringstream f(text); std::string weather; int m = 0;
    if (!(f >> p.car >> weather >> p.credits >> m) || p.car.size() != 3 || (p.car[0] != 'F' && p.car[0] != 'P')) return false;
    p.minutes = m; o = p; return true;
  }
  if (!readLines(text, "DROUB2", p.all)) return false;
  for (const auto& e : p.all) {
    const std::string &k = e.first, &v = e.second;
    if (k == "car") p.car = v; else if (k == "credits") p.credits = std::atoi(v.c_str()); else if (k == "minutes") p.minutes = std::strtod(v.c_str(), nullptr);
    else if (k == "coupe") p.coupe = std::atoi(v.c_str());
    else if (k.rfind("won.", 0) == 0) p.won.insert(k.substr(4)); else if (k.rfind("view.", 0) == 0) p.views.insert(k.substr(5));
    else if (k.rfind("setup.", 0) == 0) p.setup[k.substr(6)] = v;
  }
  o = p; return true;
}
// Old free cars and the new car with the closest character.
struct Map { const char* from; const char* to; };
inline constexpr Map kCars[] = {{"F01", "DZ03"}, {"F02", "DZ02"}, {"F03", "DZ16"}, {"F04", "DZ07"}, {"F05", "DZ06"}, {"F06", "DZ01"}, {"F07", "DZ19"}, {"F08", "DZ20"}, {"F09", "DZ18"}, {"F10", "DZ08"}};
inline std::set<std::string> owned(const Old& o) {
  std::set<std::string> s = {"F01", "F02", "F03"};
  const char* won[] = {"BR01", "F04", "BR05", "F05", "BR02", "F07", "BR03", "F08", "BR04", "F09"};
  for (int i = 0; i < 10; i += 2) if (o.won.count(won[i])) s.insert(won[i + 1]);
  if (o.coupe >= 4) s.insert("F06");
  if (o.views.size() >= 3) s.insert("F10");
  return s;
}
inline constexpr int kDinarsPerCredit = 10, kDinarsPerOldPart = 2500;
}  // namespace legacy

struct Profile {
  Wallet wallet;
  PlateOffice plates;
  std::map<std::string, OwnedCar> garage;
  std::string car = "DZ03", weather = "clear", mode = "free";
  double minutes = 16 * 60 + 30, wetness = 0;
  bool engineOn = false, warned = false, hasPosition = false, onFoot = false;
  Vec3 pos, foot; double yaw = 0, footYaw = 0;
  int walkCamera = 0, driveCamera = 0;                    // remembered separately
  Bag hands, boot;
  Shop bakery = newBakery();
  BreadRun bread;
  int sales = 0;
  std::map<std::string, std::string> dormant;             // retired regions and keys from newer versions

  Profile() { garage["DZ03"] = {"P-DZ03", 86000, 0.6, 0, 0, 0}; plates.plateFor("P-DZ03", 2003); }
  bool owns(const std::string& id) const { return garage.count(id) > 0; }
  int locked() const { return static_cast<int>(std::size(kVehicles)) - static_cast<int>(garage.size()); }
  const std::string plate(const std::string& id) const { const auto g = garage.find(id); if (g == garage.end()) return ""; const auto p = plates.byVehicle.find(g->second.vehicleId); return p == plates.byVehicle.end() ? "" : p->second; }

  CarDeal buyCar(const std::string& id, bool confirmed) {
    const VehicleSpec* v = findVehicle(id);
    if (!v || owns(id)) return CarDeal::AlreadyOwned;
    if (!confirmed) return CarDeal::NotConfirmed;
    if (!wallet.apply("car.buy." + id + "." + std::to_string(sales), -v->priceDzd)) return CarDeal::NoMoney;
    OwnedCar c; c.vehicleId = "P-" + id + (sales ? "-" + std::to_string(sales) : ""); c.km = 40000 + 9000.0 * (2024 - v->year);
    // The workshop's Yemma 4 keeps its plate and its restoration when the player buys it.
    if (id == "DZ01") { c.vehicleId = "W-DZ01"; c.restored = std::atoi(dormant["story.dz01"].c_str()); }
    plates.plateFor(c.vehicleId, v->year);
    garage[id] = c;
    return CarDeal::Done;
  }
  int resale(const std::string& id) const { const VehicleSpec* v = findVehicle(id); const auto g = garage.find(id); return v && g != garage.end() ? static_cast<int>(v->priceDzd * 0.6 * (1 - 0.5 * clamp01(g->second.damage))) : 0; }
  CarDeal sellCar(const std::string& id, bool confirmed) {
    if (!owns(id)) return CarDeal::NotOwned;
    if (garage.size() < 2) return CarDeal::LastCar;
    if (id == car) return CarDeal::InUse;
    if (!confirmed) return CarDeal::NotConfirmed;
    ++sales;
    wallet.apply("car.sell." + id + "." + std::to_string(sales), resale(id));
    if (id == "DZ01") dormant["story.dz01"] = std::to_string(garage[id].restored);
    garage.erase(id);                                      // the plate stays reserved: that car still exists in the city
    return CarDeal::Done;
  }

  std::string toText() const {
    std::ostringstream o; o.precision(10);
    o << "car=" << car << "\nweather=" << weather << "\nmode=" << mode << "\nminutes=" << minutes << "\nwetness=" << wetness << "\nengine=" << engineOn << "\nwarned=" << warned
      << "\nonfoot=" << onFoot << "\nwalkcam=" << walkCamera << "\ndrivecam=" << driveCamera << "\nsales=" << sales << '\n';
    if (hasPosition) o << "pos=" << pos.x << ' ' << pos.y << ' ' << pos.z << ' ' << yaw << "\nfoot=" << foot.x << ' ' << foot.y << ' ' << foot.z << ' ' << footYaw << '\n';
    o << "bread=" << static_cast<int>(bread.stage) << ' ' << bread.run << ' ' << bread.minutes << ' ' << bread.condition << ' ' << bread.fuelCost << '\n';
    for (const auto& e : garage) o << "own." << e.first << '=' << e.second.vehicleId << ' ' << e.second.km << ' ' << e.second.fuel << ' ' << e.second.damage << ' ' << e.second.restored << ' ' << e.second.paint << '\n';
    for (const auto& e : plates.byVehicle) o << "plate." << e.first << '=' << e.second << '\n';
    for (const auto& e : wallet.receipts) o << "pay." << e.first << '=' << e.second << '\n';
    for (const auto& e : hands.items) o << "hands." << e.first << '=' << e.second << '\n';
    for (const auto& e : boot.items) o << "boot." << e.first << '=' << e.second << '\n';
    for (const auto& e : bakery.stock) o << "bakery." << e.first << '=' << e.second << '\n';
    for (const auto& e : dormant) o << e.first << '=' << e.second << '\n';
    const std::string body = o.str();
    return "DROUB3 " + std::to_string(legacy::checksum(body)) + "\n" + body;
  }
  bool fromText(const std::string& text) {
    std::map<std::string, std::string> kv;
    if (!legacy::readLines(text, "DROUB3", kv)) {
      legacy::Old old;
      if (!legacy::read(text, old)) return false;
      *this = fromOld(old);
      return true;
    }
    Profile p; p.garage.clear(); p.plates = {}; p.bakery.stock.clear();
    for (const auto& e : kv) {
      const std::string &k = e.first, &v = e.second; const double n = std::strtod(v.c_str(), nullptr); const int i = static_cast<int>(n);
      const size_t dot = k.find('.'); const std::string g = k.substr(0, dot), r = dot == std::string::npos ? "" : k.substr(dot + 1);
      std::istringstream s(v);
      if (k == "car") p.car = v; else if (k == "weather") p.weather = v; else if (k == "mode") p.mode = v; else if (k == "minutes") p.minutes = n; else if (k == "wetness") p.wetness = n;
      else if (k == "engine") p.engineOn = i; else if (k == "warned") p.warned = i; else if (k == "onfoot") p.onFoot = i; else if (k == "walkcam") p.walkCamera = i; else if (k == "drivecam") p.driveCamera = i; else if (k == "sales") p.sales = i;
      else if (k == "pos") p.hasPosition = static_cast<bool>(s >> p.pos.x >> p.pos.y >> p.pos.z >> p.yaw);
      else if (k == "foot") s >> p.foot.x >> p.foot.y >> p.foot.z >> p.footYaw;
      else if (k == "bread") { int st = 0; s >> st >> p.bread.run >> p.bread.minutes >> p.bread.condition >> p.bread.fuelCost; p.bread.stage = static_cast<BreadRun::Stage>(std::clamp(st, 0, 5)); }
      else if (g == "own" && findVehicle(r)) { OwnedCar c; s >> c.vehicleId >> c.km >> c.fuel >> c.damage >> c.restored >> c.paint; p.garage[r] = c; }
      else if (g == "plate") p.plates.restore(r, v); else if (g == "pay") p.wallet.receipts[r] = i;
      else if (g == "hands") p.hands.items[r] = i; else if (g == "boot") p.boot.items[r] = i; else if (g == "bakery") p.bakery.stock[r] = i;
      else p.dormant[k] = v;
    }
    if (p.garage.empty()) return false;
    if (!p.owns(p.car)) p.car = p.garage.begin()->first;
    *this = p;
    return true;
  }
  // Old progress moves once: cars by role, credits and unusable parts as dinars, regions kept asleep under "old.".
  static Profile fromOld(const legacy::Old& o) {
    Profile p;
    const std::set<std::string> had = legacy::owned(o);
    for (const legacy::Map& m : legacy::kCars) if (had.count(m.from) && !p.owns(m.to)) {
      const VehicleSpec* v = findVehicle(m.to);
      OwnedCar c; c.vehicleId = "P-" + std::string(m.to); c.km = 60000; if (std::string(m.to) == "DZ01") { c.vehicleId = "W-DZ01"; c.restored = 4; }
      p.plates.plateFor(c.vehicleId, v->year); p.garage[m.to] = c;
    }
    for (const legacy::Map& m : legacy::kCars) if (o.car == m.from && p.owns(m.to)) p.car = m.to;
    p.wallet.apply("old.credits", o.credits * legacy::kDinarsPerCredit);
    if (!o.setup.empty()) p.wallet.apply("old.parts", static_cast<int>(o.setup.size()) * legacy::kDinarsPerOldPart);
    p.minutes = o.minutes;
    for (const auto& e : o.all) p.dormant["old." + e.first] = e.second;
    p.dormant["old.car"] = o.car;
    return p;                                              // no position: the car starts in the Algiers garage
  }
};

inline bool readFile(const std::string& path, std::string& out) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  std::ostringstream s; s << f.rdbuf(); out = s.str();
  return true;
}
// Writes a new file, keeps the previous one as .bak, then swaps. The first save after an upgrade also keeps the old file as .v2.
inline bool saveProfile(const Profile& p, const std::string& path) {
  { std::ofstream f(path + ".new", std::ios::binary | std::ios::trunc); f << p.toText(); if (!f.flush()) return false; }
  std::string old; Profile probe;
  if (readFile(path, old) && probe.fromText(old)) {
    if (old.rfind("DROUB3", 0) != 0) { std::ofstream k(path + ".v2", std::ios::binary | std::ios::trunc); k << old; }
    std::remove((path + ".bak").c_str()); std::rename(path.c_str(), (path + ".bak").c_str());
  } else std::remove(path.c_str());
  return std::rename((path + ".new").c_str(), path.c_str()) == 0;
}
inline bool loadProfile(Profile& p, const std::string& path) {
  std::string t;
  for (const char* ext : {"", ".new", ".bak"}) if (readFile(path + ext, t) && p.fromText(t)) return true;
  return false;
}

}  // namespace droub
