// Tests for the Algiers corridor and the everyday rules. No Unreal needed.
#include <cstdio>
#include "../Source/Core/DroubAlgiers.h"
#include "../Source/Core/DroubLife.h"
using namespace droub;
static int gChecks = 0, gFails = 0;
#define CHECK(c) do { ++gChecks; if (!(c)) { ++gFails; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

struct Trip { bool arrived = false; double metres = 0, seconds = 0, worstAt = 0, worstOff = 0, top = 0, km = 0; int resets = 0; Vec3 end; double endYaw = 0; BreadRun* job = nullptr; };
// Drives a real car along a GPS route on the right-hand side, with the ground height of the route.
static Trip driveRoute(const char* car, const std::vector<Vec3>& pts, double yaw, BreadRun* job = nullptr) {
  Trip t; if (pts.size() < 2) return t;
  Path path; path.set(sampleSpline(pts, 1e9)); t.metres = path.length();
  VehicleSim sim(*findVehicle(car)); sim.place(path.at(0), yaw); sim.toggleIgnition();
  AiDriver ai; ai.style = {"tester", 0.42, 1.5, 1.2, 0.45};
  const double dt = 1.0 / 60;
  for (int f = 0; f < 60 * 1500; ++f) {
    GroundSample g[4];
    for (int i = 0; i < 4; ++i) g[i].z = path.at(path.project(sim.wheelWorld(i), nullptr, ai.along, 30)).z;
    Inputs in = ai.drive(sim, path, {}, 0, dt);
    // Slow for the sharp corners of a town grid and for the posted limit.
    double limit = 14; for (double a = 2; a < 45; a += 3) { const double turn = std::abs(wrapAngle(path.heading(ai.along + a + 4) - path.heading(ai.along + a - 4))); if (turn > 0.35) limit = std::min(limit, std::sqrt(9 + 5 * a)); }
    if (sim.vLong > limit) { in.throttle = 0; in.brake = std::max(in.brake, clamp01((sim.vLong - limit) * 0.4)); }
    const Vec3 was = sim.pos;
    sim.step(dt, in, g, 0);
    if (job) job->step(dt * 20 / 60, dist3(was, sim.pos), sim.lastAccel, 0);
    double off; path.project(sim.pos, &off, ai.along, 40); if (off > t.worstOff) { t.worstOff = off; t.worstAt = ai.along; } t.top = std::max(t.top, sim.speedKmh()); t.resets += ai.needsReset; t.seconds += dt;
    if (ai.along > path.length() - 9 && sim.speed() < 0.3) { t.arrived = true; break; }
  }
  t.end = sim.pos; t.endYaw = sim.yaw; return t;
}

int main() {
  AlgiersCity city;
  const auto &garage = AlgiersCity::place("garage"), &bakery = AlgiersCity::place("bakery"), &family = AlgiersCity::place("family"), &parking = AlgiersCity::place("parking"), &sea = AlgiersCity::place("waterfront");

  // ---- One playable wilaya and twenty cars
  { int open = 0; for (const WilayaInfo& w : kWilayas) { open += w.playable; CHECK(w.playable == (w.code == 16)); } CHECK(open == 1 && std::size(kWilayas) == 69); CHECK(std::size(kVehicles) == 20); }

  // ---- Map orientation and scale against known coordinates (UTM distances worked out separately)
  { const Vec3 p = AlgiersCity::node(parking.node), s = AlgiersCity::node(sea.node); CHECK(s.y < p.y);   // the sea side is north
    CHECK(std::abs(p.x - 1369.5) < 3 && std::abs(p.y + 268) < 4); CHECK(city.ground({p.x, p.y - 900, 0}) == 0); CHECK(city.ground(p) == 1); }
  // ---- Every road point reaches every other one legally (checked through the garage and back)
  { std::vector<char> seen(city.out.size()), back(city.out.size()); std::vector<std::vector<int>> in(city.out.size()); for (const auto& s : city.steps) in[s.to].push_back(s.from);
    const auto fill = [&](std::vector<char>& v, bool fwd) { std::vector<int> q{garage.node}; v[garage.node] = 1; while (!q.empty()) { const int n = q.back(); q.pop_back(); if (fwd) { for (int s : city.out[n]) if (!v[city.steps[s].to]) { v[city.steps[s].to] = 1; q.push_back(city.steps[s].to); } } else for (int m : in[n]) if (!v[m]) { v[m] = 1; q.push_back(m); } } };
    fill(seen, true); fill(back, false); int bad = 0, roads = 0; for (size_t i = 0; i < city.out.size(); ++i) if (!city.out[i].empty() || !in[i].empty()) { ++roads; bad += !(seen[i] && back[i]); } CHECK(bad == 0); std::printf("%d road points, %d unreachable\n", roads, bad); }
  // ---- One-way streets are only offered in their direction
  { int wrong = 0; for (const auto& s : city.steps) { const algiers::Way& w = algiers::kWays[s.way]; if (!w.oneway) continue; bool ok = false; for (int i = 0; i + 1 < w.count; ++i) ok = ok || (algiers::kWayNodes[w.first + i] == s.from && algiers::kWayNodes[w.first + i + 1] == s.to); wrong += !ok; } CHECK(wrong == 0); }
  // ---- Turn bans hold on every route we use, and no route goes the wrong way
  const auto legal = [&](const std::vector<Vec3>& r) { std::vector<int> n; for (size_t i = 1; i < r.size(); ++i) for (size_t k = 0; k < std::size(algiers::kNodes); ++k) { const Vec3 q = AlgiersCity::node(static_cast<int>(k)); if (q.x == r[i].x && q.y == r[i].y && !city.out[k].empty()) { n.push_back(static_cast<int>(k)); break; } }
    if (n.size() + 1 != r.size()) return false;
    for (size_t i = 1; i < n.size(); ++i) { bool link = false; for (int s : city.out[n[i - 1]]) link = link || city.steps[s].to == n[i]; if (!link || (i > 1 && !city.turnAllowed(n[i - 2], n[i - 1], n[i]))) return false; } return true; };

  // ---- Every imported building closes into a full roof
  { int bad = 0; for (const algiers::Block& b : algiers::kBlocks) { std::vector<Vec3> o; for (int i = 0; i < b.count; ++i) o.push_back({algiers::kCorners[b.first + i].x / 100.0, algiers::kCorners[b.first + i].y / 100.0, 0}); double want = 0, got = 0; for (size_t i = 0; i < o.size(); ++i) { const Vec3 &p = o[i], &q = o[(i + 1) % o.size()]; want += p.x * q.y - q.x * p.y; }
    const std::vector<int> t = triangulate(o); for (size_t i = 0; i < t.size(); i += 3) got += (o[t[i + 1]].x - o[t[i]].x) * (o[t[i + 2]].y - o[t[i]].y) - (o[t[i + 1]].y - o[t[i]].y) * (o[t[i + 2]].x - o[t[i]].x); bad += std::abs(std::abs(want) - got) > 0.02 * std::abs(want); }
    std::printf("%d buildings, %d with an incomplete roof\n", static_cast<int>(std::size(algiers::kBlocks)), bad); CHECK(bad <= 5); }
  // ---- Solid ground under every road at street level
  { int holes = 0; for (const algiers::Way& w : algiers::kWays) for (int i = 0; i < w.count; ++i) { const Vec3 p = AlgiersCity::node(algiers::kWayNodes[w.first + i]); holes += p.z < 0.3 && city.ground(p) == 0; } CHECK(holes == 0); }

  // ---- The plots stand clear of the roads, and their doors face a road
  for (const auto* p : {&garage, &bakery, &family}) { for (double a : {-0.5, 0.5}) for (double b : {-0.5, 0.5}) CHECK(city.nearest(AlgiersCity::at(*p, a * p->deep, b * p->wide)).off > p->back - 0.6);
    CHECK(city.nearest(AlgiersCity::at(*p, p->deep / 2 + p->back + 1.5)).on()); }

  // ---- First delivery driven for real: garage, bakery, family, then Les Sablettes and back
  Profile me; CHECK(me.garage.size() == 1 && me.locked() == 19 && me.owns("DZ03") && me.wallet.balance() == 0);
  const Vec3 street = AlgiersCity::at(garage, garage.deep / 2 + garage.back + 1.5);
  const auto go = [&](const char* name, const Vec3& from, double yaw, const algiers::Place& to, BreadRun* job) {
    const std::vector<Vec3> r = city.route(from, yaw, to.node); CHECK(!r.empty() && legal(r)); const Trip t = driveRoute("DZ03", r, r.size() > 1 ? AlgiersCity::headingBetween(r[0], r[1]) : yaw, job);
    std::printf("%s: %.0f m, %.0f s, top %.0f km/h, off-line max %.1f m at %.0f, resets %d%s\n", name, t.metres, t.seconds, t.top, t.worstOff, t.worstAt, t.resets, t.arrived ? "" : "  NOT ARRIVED");
    CHECK(t.arrived && t.resets == 0 && t.worstOff < 7); return t; };
  me.bread.accept(); CHECK(!me.bread.load(me.hands, me.boot));                       // nothing to load yet
  Trip t = go("garage to bakery", street, garage.yaw + 1.57, bakery, &me.bread);
  CHECK(me.bread.collect(me.hands) && !me.bread.collect(me.hands)); CHECK(me.wallet.balance() == 0);   // prepaid, never charged
  { Profile r; CHECK(r.fromText(me.toText())); CHECK(r.bread.stage == BreadRun::Stage::CarryToCar && r.hands.count("family_bread") == 1); me = r; }   // save in the middle
  CHECK(me.bread.load(me.hands, me.boot) && me.hands.used() == 0);
  t = go("bakery to family", t.end, t.endYaw, family, &me.bread);
  CHECK(me.bread.unload(me.hands, me.boot)); CHECK(me.bread.deliver(me.hands, me.wallet)); CHECK(!me.bread.deliver(me.hands, me.wallet));
  std::printf("delivery bill: %d - %d fuel = %d DZD, condition %.2f, %.0f game minutes\n", me.bread.bill.gross, me.bread.bill.fuel, me.bread.bill.net, me.bread.condition, me.bread.minutes);
  CHECK(me.wallet.balance() == me.bread.bill.net && me.bread.bill.net > 2000 && !me.bread.bill.late);
  t = go("family to Sablettes parking", t.end, t.endYaw, parking, nullptr);
  go("Sablettes back to garage", t.end, t.endYaw, garage, nullptr);
  { const std::vector<Vec3> w = city.walk(AlgiersCity::node(parking.node), sea.node); Path p; p.set(w); std::printf("parking to waterfront on foot: %.0f m\n", p.length()); CHECK(w.size() > 2 && p.length() < 900); double gap = 0; for (size_t i = 2; i < w.size(); ++i) gap = std::max(gap, len2(w[i] - w[i - 1])); CHECK(gap < 200); }
  // Missed turn: the GPS finds a new route by itself
  { CityGps g; CHECK(g.set(city, street, garage.yaw, parking.node, false)); for (int i = 0; i < 200; ++i) g.update(city, g.path.at(3), 0, 0.02); CHECK(g.reroutes == 0); const Vec3 lost = AlgiersCity::node(family.node); for (int i = 0; i < 60; ++i) g.update(city, lost, 0, 0.1); CHECK(g.reroutes == 1 && g.active); }

  // ---- Free driving: the same surface gives the same speed on a road and off it
  { const auto run = [&](Surface s, Vec3 at) { VehicleSim c(*findVehicle("DZ03")); c.place(at, 0); c.toggleIgnition(); GroundSample g[4]; for (auto& x : g) x.surface = s; Inputs in; in.throttle = 1; for (int i = 0; i < 900; ++i) c.step(1.0 / 60, in, g, 0); return c.vLong; };
    const double road = run(Surface::Asphalt, AlgiersCity::node(parking.node)), lot = run(Surface::Asphalt, {5000, 5000, 0}), dirt = run(Surface::Dirt, {5000, 5000, 0}); CHECK(road == lot && dirt > 5 && dirt <= road + 0.01); }

  // ---- Shop: everything changes together, once
  { Profile p; p.wallet.apply("gift", 100); const double noon = 720; Shop& b = p.bakery;
    CHECK(b.buy(p.wallet, p.hands, "matlouh", 1, "r1", false, noon) == Buy::NotConfirmed); CHECK(b.buy(p.wallet, p.hands, "matlouh", 1, "r1", true, 300) == Buy::Closed);
    CHECK(b.buy(p.wallet, p.hands, "matlouh", 2, "r1", true, noon) == Buy::Done); CHECK(b.buy(p.wallet, p.hands, "matlouh", 2, "r1", true, noon) == Buy::Repeated);
    CHECK(p.wallet.balance() == 20 && b.stock["matlouh"] == 28 && p.hands.count("matlouh") == 2);
    CHECK(b.buy(p.wallet, p.hands, "matlouh", 1, "r2", true, noon) == Buy::NoMoney); CHECK(p.wallet.balance() == 20 && b.stock["matlouh"] == 28);
    p.wallet.apply("gift2", 5000); CHECK(b.buy(p.wallet, p.hands, "baguette", 7, "r3", true, noon) == Buy::NoRoom); b.stock["water"] = 1; CHECK(b.buy(p.wallet, p.hands, "water", 2, "r4", true, noon) == Buy::NoStock);
    CHECK(b.buy(p.wallet, p.hands, "water", -3, "r5", true, noon) == Buy::NoStock); CHECK(p.wallet.balance() == 5020); }

  // ---- Garage: buy all twenty, no double charge, last car protected
  { Profile p; CHECK(p.buyCar("DZ19", true) == CarDeal::NoMoney && p.garage.size() == 1); p.wallet.apply("jobs", 5000000); int before = p.wallet.balance();
    CHECK(p.buyCar("DZ19", false) == CarDeal::NotConfirmed && p.wallet.balance() == before); CHECK(p.buyCar("DZ19", true) == CarDeal::Done); CHECK(p.buyCar("DZ19", true) == CarDeal::AlreadyOwned); CHECK(p.wallet.balance() == before - 19000);
    { Profile q; CHECK(q.fromText(p.toText())); CHECK(q.buyCar("DZ19", true) == CarDeal::AlreadyOwned && q.wallet.balance() == p.wallet.balance() && q.plate("DZ19") == p.plate("DZ19")); }
    const std::string plate = p.plate("DZ19"); CHECK(p.sellCar("DZ03", true) == CarDeal::InUse); CHECK(p.sellCar("DZ19", true) == CarDeal::Done && p.sellCar("DZ19", true) == CarDeal::NotOwned); CHECK(p.sellCar("DZ03", true) == CarDeal::LastCar);
    CHECK(p.buyCar("DZ19", true) == CarDeal::Done && p.plate("DZ19") != plate);
    p.dormant["story.dz01"] = "3"; for (const VehicleSpec& v : kVehicles) if (!p.owns(v.code)) CHECK(p.buyCar(v.code, true) == CarDeal::Done); CHECK(p.garage.size() == 20 && p.locked() == 0 && p.garage["DZ01"].restored == 3);
    std::set<std::string> plates; for (const auto& g : p.garage) { const std::string n = p.plate(g.first); CHECK(n.size() == 12 && n.substr(10) == "16"); plates.insert(n); } CHECK(plates.size() == 20); }
  { PlateOffice o; std::set<std::string> s; for (int i = 0; i < 20000; ++i) s.insert(o.plateFor("T" + std::to_string(i), 1990 + i % 35)); CHECK(s.size() == 20000); CHECK(o.plateFor("T7", 2020) == o.byVehicle["T7"]); o.release("T7"); CHECK(!o.byVehicle.count("T7")); }

  // ---- Leaving the car
  CHECK(tryExit(3, 4, 0, true, true) == ExitResult::Moving); CHECK(tryExit(0, 2, 0, true, true) == ExitResult::Unstable); CHECK(tryExit(0, 4, 0, true, true) == ExitResult::Left); CHECK(tryExit(0, 4, 0, false, true) == ExitResult::Right); CHECK(tryExit(0, 4, 0, false, false) == ExitResult::Blocked);

  // ---- Indicators
  { Indicators i; const auto run = [&](double s, double steer = 0, double yaw = 0) { int clicks = 0; for (double q = 0; q < s; q += 0.01) { i.step(0.01, steer, yaw * 0.01); clicks += i.ticked; } return clicks; };
    i.press(-1); i.release(); CHECK(i.lit(-1) && !i.lit(1)); CHECK(run(1.9) >= 4 && i.side() == -1); run(0.5); CHECK(i.side() == 0);          // tap: three flashes
    i.press(1); run(0.5); i.release(); run(10); CHECK(i.side() == 1); run(1, 0.02, 0.1); run(1); CHECK(i.side() == 1); run(2, 0.8, 0.6); CHECK(i.side() == 1); run(0.1); CHECK(i.side() == 0);   // correction keeps it, a turn cancels it
    i.press(1); i.press(-1); CHECK(i.side() == -1); i.press(-1); CHECK(i.side() == 0); i.toggleHazards(); CHECK(i.lit(-1) && i.lit(1)); run(60); CHECK(i.hazards); i.toggleHazards(); CHECK(!i.lit(-1) && !i.lit(1)); }

  // ---- Job edge cases
  { Profile p; p.bread.accept(); p.bread.collect(p.hands); p.bread.load(p.hands, p.boot); p.bread.step(1, 500, 9, 6); CHECK(p.bread.condition < 0.85); p.bread.abandon(p.hands, p.boot); CHECK(!p.bread.active() && p.boot.used() == 0 && p.wallet.balance() == 0);
    for (int k = 0; k < 2; ++k) { p.bread.accept(); p.bread.collect(p.hands); p.bread.load(p.hands, p.boot); p.bread.step(k ? 90 : 10, 1000, 0, 0); p.bread.unload(p.hands, p.boot); CHECK(p.bread.deliver(p.hands, p.wallet)); CHECK(p.bread.bill.late == (k == 1)); } CHECK(p.wallet.receipts.size() == 2);
    p.hands.add("water", 5); p.bread.accept(); CHECK(!p.bread.collect(p.hands)); }          // full hands

  // ---- Saves: versions 1 and 2 move over once, damage falls back, unknown keys survive
  { const std::string f = "algiers.tmp"; const auto wipe = [&] { for (const char* e : {"", ".new", ".bak", ".v2"}) std::remove((f + e).c_str()); }; wipe();
    const auto v2 = [](const std::string& body) { return "DROUB2 " + std::to_string(legacy::checksum(body)) + "\n" + body; };
    { std::ofstream o(f); o << "F03 rain 750 1234\n"; } Profile p; CHECK(loadProfile(p, f)); CHECK(p.car == "DZ16" && p.wallet.balance() == 7500 && p.minutes == 1234 && p.garage.size() == 3 && !p.hasPosition);
    CHECK(saveProfile(p, f)); std::string kept; CHECK(readFile(f + ".v2", kept) && kept == "F03 rain 750 1234\n"); Profile q; CHECK(loadProfile(q, f) && loadProfile(q, f)); CHECK(q.wallet.balance() == 7500 && q.toText() == p.toText()); wipe();
    { std::ofstream o(f); o << v2("car=F06\nweather=clear\ncredits=2100\nreputation=30\nminutes=600\ncoupe=4\npos=430 190 0 1\nwon.BR01=1\nwon.BR03=1\nsetup.F01.engine=2\nsetup.F06.paint=1\nrecord.BR01=81.25\nfuture.key=a b\n"); }
    Profile m; CHECK(loadProfile(m, f)); CHECK(m.car == "DZ01" && m.garage["DZ01"].restored == 4 && m.owns("DZ07") && m.owns("DZ20") && !m.owns("DZ06") && m.garage.size() == 6); CHECK(m.wallet.balance() == 21000 + 5000 && !m.hasPosition); CHECK(m.dormant["old.record.BR01"] == "81.25" && m.dormant["old.future.key"] == "a b");
    CHECK(saveProfile(m, f)); m.wallet.apply("x", 10); m.hasPosition = m.onFoot = true; m.pos = {1.5, -2.25, 0.5}; m.foot = {3, 4, 0}; m.walkCamera = 1; CHECK(saveProfile(m, f)); Profile r; CHECK(loadProfile(r, f)); CHECK(r.toText() == m.toText() && r.onFoot && r.foot.y == 4 && r.walkCamera == 1);
    { std::ofstream o(f, std::ios::trunc); o << "DROUB3 1\ncar=D"; } Profile z; CHECK(loadProfile(z, f) && z.wallet.balance() == 26000); wipe(); Profile n; CHECK(!loadProfile(n, f)); }

  std::printf("%d checks, %d failed\n", gChecks, gFails);
  if (!gFails) std::puts("All Algiers tests passed");
  return gFails ? 1 : 0;
}
