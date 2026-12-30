#pragma once
// Retired in 0.1.4. Not in the game: kept for the race and rival regression tests.
#include "../DroubWorld.h"

namespace droub {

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
