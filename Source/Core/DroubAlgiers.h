#pragma once
// The Algiers corridor: Hussein Dey to Les Sablettes, from imported OpenStreetMap data. 1 unit = 1 metre on the ground.
#include <functional>
#include <map>
#include <queue>
#include <unordered_map>
#include "DroubWorld.h"
#include "Generated/AlgiersMap.h"

namespace droub {

struct RoadHit { int way = -1, seg = 0; double off = 1e9, t = 0; bool on() const { return way >= 0 && off <= 0; } };

class AlgiersCity {
 public:
  struct Step { int from, to, way; double length; };
  std::vector<Step> steps;                       // one per legal direction of travel
  std::vector<std::vector<int>> out;             // node -> steps leaving it

  AlgiersCity() {
    using namespace algiers;
    out.resize(std::size(kNodes)); walk_.resize(std::size(kNodes));
    for (int w = 0; w < static_cast<int>(std::size(kWays)); ++w)
      for (int i = 0; i + 1 < kWays[w].count; ++i) {
        const int a = kWayNodes[kWays[w].first + i], b = kWayNodes[kWays[w].first + i + 1];
        add(a, b, w); if (!kWays[w].oneway) add(b, a, w);
        walkLink(a, b, kWays[w].cls >= 8 ? 1.3 : 6.0);   // walkers prefer footpaths and avoid big roads
        const Vec3 p = node(a), q = node(b);
        for (int gx = cell(std::min(p.x, q.x) - 20); gx <= cell(std::max(p.x, q.x) + 20); ++gx)
          for (int gy = cell(std::min(p.y, q.y) - 20); gy <= cell(std::max(p.y, q.y) + 20); ++gy) grid_[key(gx, gy)].push_back({w, i});
      }
    for (const Way& f : kFoot) for (int i = 0; i + 1 < f.count; ++i) walkLink(kFootNodes[f.first + i], kFootNodes[f.first + i + 1], 1.0);
    for (const Turn& t : kNoTurn) banned_[t.via].push_back({t.from, t.to});
    for (const Land& l : kLand) land_[l.y].push_back(&l);
  }
  static Vec3 node(int i) { const algiers::Node& n = algiers::kNodes[i]; return {n.x / 100.0, n.y / 100.0, n.z / 100.0}; }
  static const algiers::Place& place(const char* id) { for (const algiers::Place& p : algiers::kPlaces) if (std::string(id) == p.id) return p; return algiers::kPlaces[0]; }
  // A point inside a plot. `ahead` is metres towards the street, `side` metres to the right when facing it.
  static Vec3 at(const algiers::Place& p, double ahead, double side = 0) {
    const double c = std::cos(p.yaw), s = std::sin(p.yaw);
    return {p.x / 100.0 + c * ahead - s * side, p.y / 100.0 + s * ahead + c * side, 0};
  }
  static double headingBetween(const Vec3& a, const Vec3& b) { return std::atan2(b.y - a.y, b.x - a.x); }

  // Closest road. `off` is the distance outside its edge (negative on the road).
  RoadHit nearest(const Vec3& p, bool wideSearch = false) const {
    RoadHit best;
    const int r = wideSearch ? 8 : 0;
    for (int gx = cell(p.x) - r; gx <= cell(p.x) + r; ++gx) for (int gy = cell(p.y) - r; gy <= cell(p.y) + r; ++gy) {
      const auto it = grid_.find(key(gx, gy));
      if (it == grid_.end()) continue;
      for (const auto& e : it->second) {
        const algiers::Way& w = algiers::kWays[e.first];
        const Vec3 a = node(algiers::kWayNodes[w.first + e.second]), d = node(algiers::kWayNodes[w.first + e.second + 1]) - a;
        const double t = clamp01(dot2(p - a, d) / std::max(1e-9, dot2(d, d)));
        const Vec3 q = a + d * t;
        const double off = len2(p - q) - w.width / 2 + 2 * std::max(0.0, std::abs(p.z - q.z) - 2.5);  // the road above is not this road
        if (off < best.off) best = {e.first, e.second, off, t};
      }
    }
    return best;
  }
  // 0 water, 1 ground, 2 sand
  int ground(const Vec3& p) const {
    const double y0 = algiers::kLand[0].y;
    const int row = static_cast<int>(y0 + std::floor((p.y - y0) / algiers::kLandCell) * algiers::kLandCell);
    for (int y : {row, row - 1, row + 1}) { const auto it = land_.find(y); if (it != land_.end()) for (const algiers::Land* l : it->second) if (p.x >= l->x && p.x < l->x2) return l->kind; }
    return 0;
  }

  // Legal driving route: one-way streets, turn bans, no U-turn except at a dead end.
  std::vector<Vec3> route(const Vec3& from, double yaw, int target) const {
    const RoadHit h = nearest(from, true);
    if (h.way < 0) return {};
    const algiers::Way& w = algiers::kWays[h.way];
    const int a = algiers::kWayNodes[w.first + h.seg], b = algiers::kWayNodes[w.first + h.seg + 1];
    const Vec3 pa = node(a), pb = node(b), start = pa + (pb - pa) * h.t, goal = node(target);
    std::vector<double> cost(steps.size(), 1e18); std::vector<int> prev(steps.size(), -1);
    using Q = std::pair<double, int>; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q;
    const auto begin = [&](int f, int t) {
      for (int s : out[f]) if (steps[s].to == t && steps[s].way == h.way) {
        const double turn = std::abs(wrapAngle(headingBetween(node(f), node(t)) - yaw)) > 1.9 ? 60 : 0;   // prefer the way the car faces
        cost[s] = dist3(start, node(t)) + turn; q.push({cost[s] + dist3(node(t), goal), s});
      }
    };
    begin(a, b); begin(b, a);
    int last = -1;
    while (!q.empty()) {
      const int s = q.top().second; const double f = q.top().first; q.pop();
      if (steps[s].to == target) { last = s; break; }
      if (f > cost[s] + dist3(node(steps[s].to), goal) + 1e-6) continue;
      for (int n : out[steps[s].to]) {
        if (!turnAllowed(steps[s].from, steps[s].to, steps[n].to)) continue;
        const double c = cost[s] + steps[n].length;
        if (c + 1e-9 < cost[n]) { cost[n] = c; prev[n] = s; q.push({c + dist3(node(steps[n].to), goal), n}); }
      }
    }
    if (last < 0) return {};
    std::vector<Vec3> p;
    for (int s = last; s >= 0; s = prev[s]) p.push_back(node(steps[s].to));
    p.push_back(start); std::reverse(p.begin(), p.end());
    return p;
  }
  bool turnAllowed(int from, int via, int to) const {
    if (from == to) { int exits = 0; for (int s : out[via]) exits += steps[s].to != from; return exits == 0; }
    const auto it = banned_.find(via);
    if (it != banned_.end()) for (const auto& t : it->second) if (t.first == from && t.second == to) return false;
    return true;
  }
  // Walking route over footpaths, promenades, steps and quiet streets.
  std::vector<Vec3> walk(const Vec3& from, int target) const {
    int a = -1; double bd = 1e18;
    for (size_t i = 0; i < walk_.size(); ++i) if (!walk_[i].empty()) { const double d = dist3(node(static_cast<int>(i)), from); if (d < bd) { bd = d; a = static_cast<int>(i); } }
    std::vector<double> cost(walk_.size(), 1e18); std::vector<int> prev(walk_.size(), -1);
    using Q = std::pair<double, int>; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q;
    cost[a] = 0; q.push({0, a});
    while (!q.empty()) {
      const double c = q.top().first; const int n = q.top().second; q.pop();
      if (n == target) break;
      if (c > cost[n]) continue;
      for (const auto& e : walk_[n]) if (c + e.second < cost[e.first]) { cost[e.first] = c + e.second; prev[e.first] = n; q.push({cost[e.first], e.first}); }
    }
    if (cost[target] > 1e17) return {};
    std::vector<Vec3> p; for (int n = target; n >= 0; n = prev[n]) p.push_back(node(n));
    p.push_back(from); std::reverse(p.begin(), p.end());
    return p;
  }

 private:
  std::unordered_map<long long, std::vector<std::pair<int, int>>> grid_;
  std::unordered_map<int, std::vector<std::pair<int, int>>> banned_;
  std::vector<std::vector<std::pair<int, double>>> walk_;
  std::unordered_map<int, std::vector<const algiers::Land*>> land_;
  static int cell(double v) { return static_cast<int>(std::floor(v / 40)); }
  static long long key(int x, int y) { return static_cast<long long>(x) * 4294967296LL + y; }
  void add(int a, int b, int w) { out[a].push_back(static_cast<int>(steps.size())); steps.push_back({a, b, w, dist3(node(a), node(b))}); }
  void walkLink(int a, int b, double weight) { const double d = dist3(node(a), node(b)) * weight; walk_[a].push_back({b, d}); walk_[b].push_back({a, d}); }
};

// Guidance only. It never touches the throttle, the brakes or the steering.
class CityGps {
 public:
  Path path;
  bool active = false, walking = false;
  int target = -1, reroutes = 0;
  double remaining = 0;
  bool set(const AlgiersCity& c, const Vec3& from, double yaw, int node, bool onFoot) {
    target = node; walking = onFoot;
    path.set(onFoot ? c.walk(from, node) : c.route(from, yaw, node));
    active = path.pts.size() > 1; at_ = 0; remaining = path.length(); wait_ = 2;
    return active;
  }
  void clear() { active = false; path.set({}); remaining = 0; }
  void update(const AlgiersCity& c, const Vec3& p, double yaw, double dt) {
    if (!active) return;
    double off = 0;
    at_ = path.project(p, &off, at_, 80);
    remaining = path.length() - at_;
    wait_ -= dt;
    if (off > (walking ? 25 : 30) && wait_ < 0) { ++reroutes; const int n = target; if (!set(c, p, yaw, n, walking)) target = n; }
  }
 private:
  double at_ = 0, wait_ = 0;
};

}  // namespace droub
