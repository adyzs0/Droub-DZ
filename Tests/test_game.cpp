// Portable tests for everything that does not need the Unreal editor.
#include <cstdio>
#include "../Source/Core/DroubAudio.h"
#include "../Source/Core/DroubRules.h"
using namespace droub;

static int gChecks = 0, gFails = 0;
#define CHECK(c) do { ++gChecks; if (!(c)) { ++gFails; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static void flat(GroundSample (&g)[4], Surface s = Surface::Asphalt) { for (auto& x : g) { x = {}; x.surface = s; } }
static void drive(VehicleSim& c, double seconds, Inputs in, double wet = 0, Surface s = Surface::Asphalt) {
  GroundSample g[4]; flat(g, s);
  for (double t = 0; t < seconds; t += 1.0 / 60) c.step(1.0 / 60, in, g, wet);
}
static VehicleSim started(const char* code) {
  VehicleSim c(*findVehicle(code)); c.place({0, 0, 0}, 0); c.toggleIgnition(); drive(c, 1, {}); return c;
}
static double brakeFrom(const char* code, double v, double wet, bool abs = true) {
  VehicleSim c = started(code); c.assists.abs = abs; c.vLong = v; const double x = c.pos.x;
  Inputs in; in.brake = 1; GroundSample g[4]; flat(g);
  for (int i = 0; i < 6000 && c.vLong > 0.3; ++i) c.step(1.0 / 60, in, g, wet);
  return c.pos.x - x;
}

struct RaceResult { bool finished = true; double time[4] = {}; int resets = 0, playerPay = 0; double worstOff = 0, maxStepAccel = 0; };
// All four cars are driven by AiDriver on the real first route.
static RaceResult runRace(const char* playerCar, double wet, double playerPace) {
  FirstDistrict w; RaceSession race; RaceResult out;
  const char* cars[4] = {playerCar, "F01", "F03", "F02"};
  std::vector<VehicleSim> sims; std::vector<AiDriver> ai(4); std::vector<Vec3> pos(4);
  for (int i = 0; i < 4; ++i) {
    sims.emplace_back(*findVehicle(cars[i]));
    const double s = 26 - 7.0 * i, h = w.sprint.heading(s);
    sims[i].place(w.sprint.at(s) + Vec3{-std::sin(h), std::cos(h), 0} * (i % 2 ? 1.9 : -1.9), h);
    sims[i].toggleIgnition();
    if (i) ai[i].style = kRivals[i - 1]; else { ai[0].style = {"player", 0.92, 1.05, -1.8, playerPace}; }
    ai[i].reset(s); pos[i] = sims[i].pos;
  }
  race.begin(gatesAlong(w.sprint, 8, 9), 1, 500, pos);
  GroundSample g[4]; flat(g);
  const double dt = 1.0 / 60;
  bool all = false;
  for (int f = 0; f < 60 * 300 && !all; ++f) {
    all = true;
    for (int i = 0; i < 4; ++i) {
      Inputs in;
      if (race.phase != RaceSession::Phase::Countdown) {
        std::vector<Vec3> others; for (int j = 0; j < 4; ++j) if (j != i) others.push_back(pos[j]);
        in = ai[i].drive(sims[i], w.sprint, others, wet, dt);
      } else in.handbrake = true;
      const double before = sims[i].speed();
      sims[i].step(dt, in, g, wet);
      out.maxStepAccel = std::max(out.maxStepAccel, (sims[i].speed() - before) / dt);
      if (ai[i].needsReset) ++out.resets;
      double off; w.sprint.project(sims[i].pos, &off); if (ai[i].along < w.sprint.length() - 12) out.worstOff = std::max(out.worstOff, off);
    }
    for (int i = 0; i < 4; ++i) pos[i] = sims[i].pos;
    out.playerPay += race.step(dt, pos, sims[0].velocity());
    // Rivals keep driving after the player finishes; measure them with a second pass.
    for (int i = 0; i < 4; ++i) {
      if (out.time[i] == 0 && ai[i].along > w.sprint.length() - 9) out.time[i] = race.time > 0 ? f * dt - 3 : 0;
      all = all && out.time[i] > 0;
    }
  }
  out.finished = all;
  return out;
}

int main() {
  // Ignition and boost
  { VehicleSim c(*findVehicle("F01")); c.place({}, 0); Inputs in; in.throttle = 1; in.boost = true; drive(c, 3, in);
    CHECK(c.speed() < 0.01 && !c.arcade.active);
    c.toggleIgnition(); drive(c, 3, in); CHECK(c.vLong > 5);
    c.toggleIgnition(); const double v = c.vLong; in.steer = 1; drive(c, 1, in); CHECK(c.vLong < v && c.vLong > 1); CHECK(std::abs(c.yaw) > 0.05); }
  { VehicleSim c = started("F01"); Inputs in; in.throttle = 1; in.boost = true; double active = 0; GroundSample g[4]; flat(g);
    c.arcade.allowed = false; drive(c, 0.5, in); CHECK(!c.arcade.active); c.arcade.allowed = true;
    for (int i = 0; i < 300; ++i) { c.step(1.0 / 60, in, g, 0); active += c.arcade.active / 60.0; } CHECK(active > 2.5 && active < 4.2); }
  // Turbo builds with load, releases on lift
  { VehicleSim c = started("P12"); Inputs in; in.throttle = 1; drive(c, 4, in); CHECK(c.turboBar > 0.6);
    bool blow = false; GroundSample g[4]; flat(g); for (int i = 0; i < 60; ++i) { c.step(1.0 / 60, {}, g, 0); blow = blow || c.blowOff; } CHECK(blow); CHECK(c.turboBar < 0.3); }
  // Automatic reverse, body motion under braking
  { VehicleSim c = started("F01"); Inputs in; in.brake = 1; drive(c, 3, in); CHECK(c.vLong < -2 && c.reversing());
    in = {}; in.throttle = 1; drive(c, 4, in); CHECK(c.vLong > 2);
    in = {}; in.brake = 1; drive(c, 0.4, in); CHECK(c.pitch < -0.003); CHECK(c.load[0] > c.load[2]); }
  // Lateral direction, countersteer room, handbrake breaks rear grip
  { VehicleSim c = started("F02"); c.vLong = 15; Inputs in; in.steer = 1; drive(c, 1, in); CHECK(c.yaw > 0.2 && c.pos.y > 0 && c.roll < 0);
    VehicleSim h = started("F02"); h.vLong = 15; in.handbrake = true; drive(h, 0.8, in); CHECK(std::abs(h.vLat) > std::abs(c.vLat)); }
  // Uphill is slower, rolling downhill works in neutral-like coasting
  { GroundSample up[4]; flat(up); VehicleSim c = started("F01"), d = started("F01"); Inputs in; in.throttle = 1;
    const double a = c.spec().wheelbase * 0.12; up[0].z = up[1].z = a;
    c.pos.z += a / 2; GroundSample g[4]; flat(g);
    for (int i = 0; i < 180; ++i) { c.step(1.0 / 60, in, up, 0); d.step(1.0 / 60, in, g, 0); } CHECK(c.vLong < d.vLong - 1); }
  // Every car in the catalogue
  double slow100 = 0, fast100 = 1e9; int ok = 0;
  for (const VehicleSpec& v : kVehicles) {
    VehicleSim c = started(v.code); Inputs in; in.throttle = 1; double t100 = 0; GroundSample g[4]; flat(g); double lo = 1e9, hi = -1e9;
    for (int i = 0; i < 60 * 60; ++i) { c.step(1.0 / 60, in, g, 0); if (!t100 && c.speedKmh() >= 100) t100 = i / 60.0; lo = std::min(lo, c.pos.z); hi = std::max(hi, c.pos.z); }
    const double dry = brakeFrom(v.code, 27.78, 0), wet = brakeFrom(v.code, 27.78, 1);
    VehicleSim s = started(v.code); s.vLong = 20; Inputs st; st.steer = 0.6; st.throttle = 0.3; drive(s, 6, st);
    const bool good = t100 > 1.5 && t100 < 32 && c.speedKmh() > 105 && c.speedKmh() < 420 && wet > dry * 1.15 && dry > 20 && dry < 75 &&
                      hi - lo < 0.4 && std::abs(s.roll) < 0.3 && std::isfinite(s.yaw) && s.yawRate > 0;
    if (!good) std::printf("  %s %s: 0-100 %.1fs top %.0f dry %.0fm wet %.0fm heave %.2f roll %.2f yawrate %.2f\n", v.code, v.name, t100, c.speedKmh(), dry, wet, hi - lo, s.roll, s.yawRate);
    ok += good; slow100 = std::max(slow100, t100); fast100 = std::min(fast100, t100);
  }
  CHECK(ok == 50);
  std::printf("cars ok %d/50, 0-100 km/h from %.1f to %.1f s\n", ok, fast100, slow100);
  CHECK(brakeFrom("F01", 27, 0, false) > brakeFrom("F01", 27, 0, true));
  // Same result at 30 and 120 frames per second
  { VehicleSim a = started("F01"), b = started("F01"); Inputs in; in.throttle = 1; in.steer = 0.1; GroundSample g[4]; flat(g);
    for (int i = 0; i < 150; ++i) a.step(1.0 / 30, in, g, 0); for (int i = 0; i < 600; ++i) b.step(1.0 / 120, in, g, 0); CHECK(std::abs(a.vLong - b.vLong) < 0.3); }
  // Wall contact never adds energy
  { VehicleSim c = started("F01"); c.vLong = 20; CHECK(c.collide({-1, 0, 0}) > 19); CHECK(c.speed() < 4); CHECK(c.collide({-1, 0, 0}) == 0); }

  // Event entry: strictly below 5 km/h
  CHECK(!canEnterEvent(true, 5.0 / 3.6, true)); CHECK(canEnterEvent(true, 4.99 / 3.6, true)); CHECK(!canEnterEvent(false, 0, true));

  // Roads and GPS
  FirstDistrict w; const auto freeOnly = [](int c) { return c == 10; };
  { const double m = [&] { Path p; p.set(w.lines[0]); return p.length(); }(); std::printf("garage to courtyard %.0f m, sprint %.0f m\n", m, w.sprint.length()); CHECK(m > 1100 && m < 1300); }
  { Gps gps; CHECK(gps.set(w.graph, w.garage, w.courtyardNode, freeOnly)); CHECK(std::abs(gps.remaining - 1230) < 100);
    gps.update(w.graph, {430, 190, 0}, freeOnly); const double r = gps.remaining; CHECK(r < 950);
    gps.update(w.graph, {250, -130, 0}, freeOnly); CHECK(gps.reroutes == 1 && gps.active);
    for (size_t i = 0; i < w.graph.nodes.size(); ++i) CHECK(!w.graph.route(w.garageNode, static_cast<int>(i), freeOnly).empty()); }
  { // Flyover: no junction with the road below
    int below = w.graph.nearest({583, 533, 0}), above = w.graph.nearest({583, 533, 7.5}); CHECK(below != above);
    CHECK(w.graph.nodes[above].pos.z > 6);
    for (const GraphEdge& e : w.graph.edges[above]) CHECK(w.graph.nodes[e.to].pos.z > 4); }
  { // Locked regions are never crossed
    RoadGraph g; g.addPolyline({{0, 0, 0}, {10, 0, 0}}, 0, 10); g.addPolyline({{10, 0, 0}, {20, 0, 0}}, 0, 15); g.addPolyline({{20, 0, 0}, {30, 0, 0}}, 0, 10);
    CHECK(g.route(0, g.nearest({30, 0, 0}), freeOnly).empty()); Ownership all; all.map = true; CHECK(g.route(0, g.nearest({30, 0, 0}), [&](int c) { return all.wilayaOpen(c); }).size() == 4); }

  // Race rules
  { RaceSession r; std::vector<Checkpoint> cps = {{Gate{{10, 0, 0}}}, {Gate{{20, 0, 0}}}, {Gate{{30, 0, 0}}}}; std::vector<Vec3> p = {{0, 0, 0}};
    auto go = [&](double x) { p[0] = {x, 0, 0}; return r.step(0.1, p, {10, 0, 0}); };
    auto count = [&] { for (int i = 0; i < 31; ++i) go(0); };
    r.begin(cps, 1, 500, p); CHECK(r.roadClosed()); for (int i = 0; i < 29; ++i) go(0); CHECK(r.phase == RaceSession::Phase::Countdown && r.time == 0); go(0); go(0);
    CHECK(r.phase == RaceSession::Phase::Running); CHECK(go(12) == 0 && r.racers[0].gates == 1); CHECK(go(22) == 0); CHECK(go(32) == 500); CHECK(!r.roadClosed());
    CHECK(go(25) == 0 && go(35) == 0);                                             // retrigger the finish
    r.begin(cps, 1, 500, {{0, 0, 0}}); count(); go(12); r.abort(); CHECK(!r.roadClosed()); CHECK(go(32) == 0);
    r.begin(cps, 1, 500, {{0, 0, 0}}); CHECK(r.racers[0].gates == 0); count(); go(12); go(22); CHECK(go(32) == 500);  // abort then restart
    r.begin(cps, 1, 500, {{0, 0, 0}}); count(); p[0] = {0, 50, 0}; r.step(0.1, p, {}); p[0] = {35, 50, 0}; r.step(0.1, p, {}); p[0] = {35, 0, 0}; r.step(0.1, p, {}); CHECK(go(25) == 0 && r.racers[0].gates == 0);  // skipped, then backwards
    r.begin(cps, 2, 500, {{0, 0, 0}}); count(); int paid = 0; for (int lap = 0; lap < 2; ++lap) { for (double x : {12., 22., 32.}) paid += go(x); p[0] = {32, 50, 0}; r.step(.1, p, {}); p[0] = {0, 50, 0}; r.step(.1, p, {}); p[0] = {0, 0, 0}; r.step(.1, p, {}); } CHECK(paid == 500); }
  { RaceSession r; std::vector<Vec3> p = {{0, 0, 0}}; r.begin({{Gate{{30, 0, 0}}}}, 1, 1, p); for (int i = 0; i < 32; ++i) r.step(0.1, p, {}); for (int i = 0; i < 15; ++i) r.step(0.1, p, {-10, 0, 0}); CHECK(r.wrongWay); }
  { // Beat the Sunrise: two branches, one gate each, shared merge and finish, 180 s limit
    WorldClock clock; CHECK(std::abs(sunriseLimitSeconds(clock) - 180) < 1e-9);
    clock.minutes = 300; clock.held = true; clock.step(10); CHECK(clock.minutes == 300); clock.held = false; clock.step(180); CHECK(std::abs(clock.minutes - 360) < 1e-6 && clock.text() == "06:00");
    std::vector<Checkpoint> cps = {{Gate{{10, 0, 0}}}, {Gate{{20, -30, 0}}, Gate{{20, 30, 0}}}, {Gate{{30, 0, 0}}}, {Gate{{40, 0, 0}}}};
    for (double side : {-30., 30., 0.}) {
      RaceSession r; std::vector<Vec3> p = {{0, 0, 0}}; r.begin(cps, 1, 1000, p, 180); int paid = 0;
      for (int i = 0; i < 32; ++i) r.step(0.1, p, {});
      for (Vec3 q : {Vec3{12, 0, 0}, Vec3{12, side, 0}, Vec3{25, side, 0}, Vec3{25, 0, 0}, Vec3{35, 0, 0}, Vec3{45, 0, 0}}) { p[0] = q; paid += r.step(0.1, p, {}); }
      CHECK(paid == (side == 0 ? 0 : 1000));
    }
    RaceSession r; std::vector<Vec3> p = {{0, 0, 0}}; r.begin(cps, 1, 1000, p, 180); for (int i = 0; i < 1900; ++i) r.step(0.1, p, {}); CHECK(r.failed && r.payout == 0); }

  // Full races on the first route with the real vehicle simulation
  for (const char* car : {"F01", "F02", "F03"}) for (double wet : {0.0, 1.0}) {
    const RaceResult r = runRace(car, wet, 1.0);
    std::printf("race %s %s: %.1f | rivals %.1f %.1f %.1f s, off-line max %.1f m, resets %d, paid %d\n", car, wet > 0 ? "wet" : "dry", r.time[0], r.time[1], r.time[2], r.time[3], r.worstOff, r.resets, r.playerPay);
    CHECK(r.finished); CHECK(r.playerPay >= 100 && r.playerPay <= 500); CHECK(r.resets == 0); CHECK(r.worstOff < 6); CHECK(r.maxStepAccel < 15);
  }

  // Weather
  { Weather x; x.target = "rain"; for (int i = 0; i < 600; ++i) x.step(0.1, 0.5); const double after = x.wetness; CHECK(after > 0.2 && after < 1); for (int i = 0; i < 900; ++i) x.step(0.1, 0.5); x.target = "clear";
    for (int i = 0; i < 600; ++i) x.step(0.1, 1); CHECK(x.rain < 0.1 && x.wetness > 0.3); for (int i = 0; i < 6000; ++i) x.step(0.1, 1); CHECK(x.wetness == 0); CHECK(std::abs(thunderDelay(3430) - 10) < 1e-9); }
  { WorldClock c; c.minutes = 12 * 60; CHECK(c.sun() > 0.9 && !c.lampsOn()); c.minutes = 0; CHECK(c.sun() < -0.5 && c.lampsOn()); }

  // Ownership: four states
  for (int s = 0; s < 4; ++s) { Ownership o; o.map = s & 1; o.cars = s & 2; CHECK(o.wilayaCount() == (o.map ? 69 : 1)); CHECK(o.selectableCars() == (o.cars ? 50 : 10)); }
  { TestStore st; CHECK(!st.purchase("DZ_CARS", false) && st.chargedCents == 0); CHECK(st.purchase("DZ_CARS", true)); CHECK(!st.purchase("DZ_CARS", true)); CHECK(st.chargedCents == 50 && !st.owned.map); CHECK(st.purchase("DZ_MAP_FULL", true) && st.chargedCents == 100); CHECK(st.restore().cars); }
  { Profile p; Ownership none, cars; cars.cars = true; CHECK(p.availableCount(none) == 3); CHECK(p.availableCount(cars) == 43);
    for (const char* e : {"BR01", "BR02", "BR03", "BR04", "BR05"}) p.eventsWon.insert(e); p.coupeStage = 4; p.viewpoints = {"a", "b", "c"}; CHECK(p.availableCount(none) == 10);
    p.car = "P18"; CHECK(std::string(p.usableCar(none).code) == "F01" && p.car == "P18"); CHECK(std::string(p.usableCar(cars).code) == "P18"); }

  // Saves
  { const std::string f = "save2.tmp"; for (const char* e : {"", ".new", ".bak"}) std::remove((f + e).c_str());
    Save old; old.car = "F03"; old.weather = "rain"; old.credits = 750; old.minutes = 1234; CHECK(old.write(f));
    Profile p; CHECK(loadProfile(p, f)); CHECK(p.car == "F03" && p.weather == "rain" && p.credits == 750 && p.minutes == 1234 && !p.hasPosition);
    p.hasPosition = true; p.pos = {1.5, -2.25, 0.5}; p.yaw = 0.7; p.setup["F03.engine"] = "2"; p.records["BR01"] = 81.25; p.eventsWon.insert("BR01"); p.wetness = 0.4; p.unknown["future.thing"] = "x y";
    CHECK(saveProfile(p, f)); Profile q; CHECK(loadProfile(q, f)); CHECK(q.toText() == p.toText() && q.setup["F03.engine"] == "2" && q.pos.y == -2.25 && q.unknown.size() == 1);
    p.credits = 900; CHECK(saveProfile(p, f));
    { std::ofstream bad(f, std::ios::trunc); bad << "DROUB2 1\ncar=F0"; } Profile z; CHECK(loadProfile(z, f) && z.credits == 750);   // damaged file -> backup
    for (const char* e : {"", ".new", ".bak"}) std::remove((f + e).c_str()); Profile n; CHECK(!loadProfile(n, f)); }

  { TwoFlashes t; CHECK(!t.step(0.1, true, true, 0, 10)); CHECK(t.step(0.4, true, true, 0, 10)); CHECK(!t.step(5, true, true, 0, 10)); CHECK(!t.step(3, true, true, 0, 10)); CHECK(!t.step(0.3, true, false, 0, 10)); CHECK(!t.step(0.3, true, true, 9, 10)); }
  { GeoTransform g; const Vec3 v = g.toGame(36.44, 4.12); CHECK(v.x > 0 && v.y < 0); }

  { CarSynth a; std::vector<float> b(48000); a.render(b.data(), 48000, 48000); double quiet = 0, loud = 0, peak = 0; for (float x : b) quiet += std::abs(x);
    a.p.rpm = 4000; a.p.load = 1; a.p.turbo = 1; a.p.skid = 1; a.p.wind = 1; a.p.blow = true; a.render(b.data(), 48000, 48000); a.render(b.data(), 48000, 48000);
    for (float x : b) { loud += std::abs(x); peak = std::max(peak, static_cast<double>(std::abs(x))); } CHECK(quiet / 48000 < 0.001); CHECK(loud / 48000 > 0.02 && peak <= 1.0); }

  std::printf("%d checks, %d failed\n", gChecks, gFails);
  if (!gFails) std::puts("All game tests passed");
  return gFails ? 1 : 0;
}
