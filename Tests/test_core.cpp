#include <cassert>
#include <cstdio>
#include "../Source/Core/DroubCore.h"
using namespace droub;

static double stopDistance(bool wet) {
  Car c; c.speed = 30; double d = 0;
  while (c.speed > 0) { c.step(0.01, 0, 1, wet); d += c.speed * 0.01; }
  return d;
}

int main() {
  Car c;
  c.step(1, 1, 0, false); assert(c.speed == 0);
  c.toggleIgnition(); c.step(1, 1, 0, false); assert(c.speed > 0);
  assert(stopDistance(true) > stopDistance(false));
  assert(!canEnterEvent(true, 20, true));
  assert(!canEnterEvent(true, 0, false));
  assert(canEnterEvent(true, 1, true));
  Race r(2, 500); r.start();
  assert(!r.checkpoint(1));
  assert(r.finish(true) == 0);
  assert(r.checkpoint(0) && r.checkpoint(1));
  assert(r.finish(false) == 0);
  assert(r.finish(true) == 500);
  assert(r.finish(true) == 0);
  Save s; s.car = "F03"; s.credits = 500; s.weather = "rain";
  assert(s.write("save.tmp"));
  Save t; assert(t.read("save.tmp"));
  assert(t.car == "F03" && t.credits == 500 && t.weather == "rain" && t.minutes == s.minutes);
  std::remove("save.tmp");
  std::puts("All core tests passed");
}
