#pragma once
// Roads, GPS, clock and weather.
#include <functional>
#include <queue>
#include "DroubTypes.h"

namespace droub {

// Equirectangular projection around Bouira with a documented distance compression.
// 1 m in game = `compression` m on the ground for long links between towns.
struct GeoTransform {
  double lat0 = 36.375, lon0 = 3.902, compression = 8.0;
  Vec3 toGame(double lat, double lon) const {
    const double r = 6371000.0, d = 0.01745329252;
    return {(lon - lon0) * d * r * std::cos(lat0 * d) / compression, -(lat - lat0) * d * r / compression, 0};
  }
};

struct Road {
  const char* name;
  std::vector<Vec3> control;
  double width = 8;
  Surface surface = Surface::Asphalt;
  bool highway = false;
  int wilaya = 10;
};

inline std::vector<Vec3> sampleSpline(const std::vector<Vec3>& c, double spacing) {
  std::vector<Vec3> out;
  for (size_t i = 0; i + 1 < c.size(); ++i) {
    const Vec3 p0 = i ? c[i - 1] : c[0] * 2 - c[1], p1 = c[i], p2 = c[i + 1];
    const Vec3 p3 = i + 2 < c.size() ? c[i + 2] : c[i + 1] * 2 - c[i];
    const int n = std::max(1, static_cast<int>(std::ceil(dist3(p1, p2) / spacing)));
    for (int j = 0; j < n; ++j) {
      const double t = static_cast<double>(j) / n, t2 = t * t, t3 = t2 * t;
      out.push_back((p1 * 2 + (p2 - p0) * t + (p0 * 2 - p1 * 5 + p2 * 4 - p3) * t2 + (p1 * 3 - p0 - p2 * 3 + p3) * t3) * 0.5);
    }
  }
  out.push_back(c.back());
  return out;
}

struct GraphNode { Vec3 pos; int wilaya = 10; };
struct GraphEdge { int to; double length; int road; };

class RoadGraph {
 public:
  std::vector<GraphNode> nodes;
  std::vector<std::vector<GraphEdge>> edges;

  int nodeAt(const Vec3& p, int wilaya) {
    // Height is part of the match, so a bridge never joins the road underneath it.
    for (size_t i = 0; i < nodes.size(); ++i)
      if (len2(nodes[i].pos - p) < 0.5 && std::abs(nodes[i].pos.z - p.z) < 1.0) return static_cast<int>(i);
    nodes.push_back({p, wilaya});
    edges.emplace_back();
    return static_cast<int>(nodes.size()) - 1;
  }
  void addPolyline(const std::vector<Vec3>& pts, int road, int wilaya, bool oneWay = false) {
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
      const int a = nodeAt(pts[i], wilaya), b = nodeAt(pts[i + 1], wilaya);
      if (a == b) continue;
      const double d = dist3(pts[i], pts[i + 1]);
      edges[a].push_back({b, d, road});
      if (!oneWay) edges[b].push_back({a, d, road});
    }
  }
  int nearest(const Vec3& p) const {
    int best = -1; double bd = 1e18;
    for (size_t i = 0; i < nodes.size(); ++i) {
      const double d = len2(nodes[i].pos - p) + 4 * std::abs(nodes[i].pos.z - p.z);
      if (d < bd) { bd = d; best = static_cast<int>(i); }
    }
    return best;
  }
  // A* over accessible wilayas only. Empty result means there is no legal route.
  std::vector<int> route(int from, int to, const std::function<bool(int)>& open) const {
    if (from < 0 || to < 0 || !open(nodes[from].wilaya) || !open(nodes[to].wilaya)) return {};
    std::vector<double> cost(nodes.size(), 1e18);
    std::vector<int> prev(nodes.size(), -1);
    using Q = std::pair<double, int>;
    std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q;
    cost[from] = 0; q.push({0, from});
    while (!q.empty()) {
      const int n = q.top().second; const double f = q.top().first; q.pop();
      if (n == to) break;
      if (f > cost[n] + dist3(nodes[n].pos, nodes[to].pos) + 1e-6) continue;
      for (const GraphEdge& e : edges[n]) {
        if (!open(nodes[e.to].wilaya)) continue;
        const double next = cost[n] + e.length;
        if (next + 1e-9 < cost[e.to]) {
          cost[e.to] = next; prev[e.to] = n;
          q.push({next + dist3(nodes[e.to].pos, nodes[to].pos), e.to});
        }
      }
    }
    if (from != to && prev[to] < 0) return {};
    std::vector<int> r;
    for (int n = to; n >= 0; n = prev[n]) r.push_back(n);
    std::reverse(r.begin(), r.end());
    return r;
  }
};

// A drivable line with fast "where am I along it" queries.
struct Path {
  std::vector<Vec3> pts;
  std::vector<double> s;  // cumulative distance
  void set(std::vector<Vec3> p) {
    pts = std::move(p); s.assign(pts.size(), 0);
    for (size_t i = 1; i < pts.size(); ++i) s[i] = s[i - 1] + dist3(pts[i - 1], pts[i]);
  }
  double length() const { return s.empty() ? 0 : s.back(); }
  // Distance along the path; `off` receives the distance from it.
  double project(const Vec3& p, double* off = nullptr, double around = -1, double window = 0) const {
    double best = 1e18, at = 0;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
      if (around >= 0 && (s[i + 1] < around - window || s[i] > around + window)) continue;
      const Vec3 d = pts[i + 1] - pts[i];
      const double l2 = std::max(1e-9, dot2(d, d)), t = clamp01(dot2(p - pts[i], d) / l2);
      const Vec3 q = pts[i] + d * t;
      const double e = len2(p - q) + 2 * std::max(0.0, std::abs(p.z - q.z) - 2);
      if (e < best) { best = e; at = s[i] + t * (s[i + 1] - s[i]); }
    }
    if (off) *off = best;
    return at;
  }
  Vec3 at(double d) const {
    if (pts.empty()) return {};
    if (d <= 0 || pts.size() == 1) return pts.front();
    if (d >= length()) return pts.back();
    const size_t i = static_cast<size_t>(std::upper_bound(s.begin(), s.end(), d) - s.begin()) - 1;
    return pts[i] + (pts[i + 1] - pts[i]) * ((d - s[i]) / std::max(1e-9, s[i + 1] - s[i]));
  }
  double heading(double d) const {
    const Vec3 a = at(std::max(0.0, d - 1)), b = at(std::min(length(), d + 1));
    return std::atan2(b.y - a.y, b.x - a.x);
  }
};

class Gps {
 public:
  Path path;
  bool active = false;
  int target = -1, reroutes = 0;
  double remaining = 0;
  bool set(const RoadGraph& g, const Vec3& from, int targetNode, const std::function<bool(int)>& open) {
    target = targetNode;
    const std::vector<int> r = g.route(g.nearest(from), targetNode, open);
    active = !r.empty();
    if (!active) { remaining = 0; path.set({}); return false; }
    std::vector<Vec3> p;
    for (int n : r) p.push_back(g.nodes[n].pos);
    path.set(p);
    remaining = path.length();
    return true;
  }
  void update(const RoadGraph& g, const Vec3& p, const std::function<bool(int)>& open) {
    if (!active || path.pts.size() < 2) return;
    double off = 0;
    const double at = path.project(p, &off);
    remaining = path.length() - at;
    if (off > 30) { ++reroutes; set(g, p, target, open); }
  }
};

struct WorldClock {
  double minutes = 18 * 60;            // minute of the day
  double realMinutesPerDay = 72;
  bool held = false;                   // paused, or frozen before GO
  double gameSecondsPerSecond() const { return 1440.0 / realMinutesPerDay; }
  void step(double dt) { if (!held) minutes = std::fmod(minutes + dt * gameSecondsPerSecond() / 60, 1440.0); }
  void advance(double m) { minutes = std::fmod(minutes + m, 1440.0); }
  std::string text() const {
    const int m = static_cast<int>(minutes) % 1440;
    std::string t = "00:00";
    t[0] = static_cast<char>('0' + m / 600); t[1] = static_cast<char>('0' + m / 60 % 10);
    t[3] = static_cast<char>('0' + m % 60 / 10); t[4] = static_cast<char>('0' + m % 10);
    return t;
  }
  // -1..1: sine of the sun's elevation on an equinox-like day (sunrise 06:00, sunset 18:30).
  double sun() const {
    if (minutes > 360 && minutes < 1110) return std::sin((minutes - 360) / 750.0 * 3.14159265);
    const double from = minutes >= 1110 ? minutes - 1110 : minutes + 330;  // 0..690 through the night
    return -std::sin(from / 690.0 * 3.14159265);
  }
  bool lampsOn() const { return sun() < 0.08; }
};

struct WeatherKind { const char* id; double rain, cloud, fog, dust, wind; bool thunder; };
inline constexpr WeatherKind kWeather[] = {
    {"clear", 0, 0.1, 0, 0, 0.2, false}, {"cloudy", 0, 0.7, 0.05, 0, 0.35, false},
    {"drizzle", 0.25, 0.8, 0.12, 0, 0.35, false}, {"rain", 0.75, 0.95, 0.2, 0, 0.55, false},
    {"storm", 1, 1, 0.25, 0, 0.9, true}, {"fog", 0, 0.6, 0.9, 0, 0.1, false},
    {"dust", 0, 0.3, 0.3, 0.9, 0.95, false}};
inline const WeatherKind& weatherById(const std::string& id) {
  for (const WeatherKind& w : kWeather) if (id == w.id) return w;
  return kWeather[0];
}
struct Weather {
  std::string target = "clear";
  double rain = 0, cloud = 0.1, fog = 0, dust = 0, wind = 0.2, wetness = 0;
  void step(double dt, double sun) {
    const WeatherKind& w = weatherById(target);
    const double b = std::min(1.0, dt / 25.0);
    rain += (w.rain - rain) * b; cloud += (w.cloud - cloud) * b; fog += (w.fog - fog) * b;
    dust += (w.dust - dust) * b; wind += (w.wind - wind) * b;
    // Fills in about a minute of heavy rain; dries over minutes, faster in the sun.
    const double drying = rain > 0.05 ? 0 : 0.0025 + 0.006 * std::max(0.0, sun) * (1 - cloud);
    wetness = clamp01(wetness + (rain * 0.018 - drying) * dt);
  }
  void settle(double wet) { const WeatherKind& w = weatherById(target); rain = w.rain; cloud = w.cloud; fog = w.fog; dust = w.dust; wind = w.wind; wetness = clamp01(wet); }
};
inline double thunderDelay(double metres) { return metres / 343.0; }

// ---- First Bouira district: garage -> underpass -> workshop courtyard -> expressway loop.
// Layout is original art inspired by the city. It is not surveyed geography.
struct FirstDistrict {
  std::vector<Road> roads;
  std::vector<std::vector<Vec3>> lines;
  RoadGraph graph;
  Vec3 garage{0, 0, 0}, courtyard{880, 505, 0}, underpass{583, 533, 0}, finish{250, -130, 0};
  int garageNode = 0, courtyardNode = 0, finishNode = 0;
  Path sprint;
  FirstDistrict() {
    roads.push_back({"Garage Street", {{0, 0, 0}, {180, 0, 0}, {320, 60, 0}, {430, 190, 0}, {440, 360, 0}, {520, 500, 0}, {680, 560, 0}, {780, 545, 0}, {880, 505, 0}}, 9});
    roads.push_back({"Expressway", {{880, 505, 0}, {1080, 425, 0}, {1240, 280, 0}, {1250, 100, 0}, {1180, -80, 0}, {1030, -190, 0}, {840, -215, 0}, {640, -190, 0}, {430, -170, 0}, {250, -130, 0}}, 12});
    roads.back().highway = true;
    roads.push_back({"Return Road", {{250, -130, 0}, {190, -80, 0}, {180, 0, 0}}, 9});
    roads.push_back({"Flyover", {{640, -190, 0}, {700, 0, 0}, {700, 250, 0}, {650, 420, 5.5}, {583, 533, 7.5}, {530, 700, 5}, {400, 800, 0}, {200, 700, 0}, {200, 440, 0}, {440, 360, 0}}, 8});
    for (size_t i = 0; i < roads.size(); ++i) {
      lines.push_back(sampleSpline(roads[i].control, 8));
      graph.addPolyline(lines.back(), static_cast<int>(i), roads[i].wilaya);
    }
    garageNode = graph.nearest(garage); courtyardNode = graph.nearest(courtyard); finishNode = graph.nearest(finish);
    sprint.set(lines[1]);
  }
  // Distance to the closest road edge at ground level; negative means on the road.
  double clearance(const Vec3& p) const {
    double best = 1e9;
    for (size_t r = 0; r < lines.size(); ++r)
      for (size_t i = 0; i + 1 < lines[r].size(); ++i) {
        const Vec3 d = lines[r][i + 1] - lines[r][i];
        const double t = clamp01(dot2(p - lines[r][i], d) / std::max(1e-9, dot2(d, d)));
        best = std::min(best, len2(p - (lines[r][i] + d * t)) - roads[r].width / 2);
      }
    return best;
  }
};

}  // namespace droub
