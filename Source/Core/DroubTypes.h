#pragma once
// Shared plain types. SI units, x forward/east, y right/south, z up (Unreal's handedness).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace droub {

struct Vec3 {
  double x = 0, y = 0, z = 0;
  Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
  Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
  Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
};
inline double dot2(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y; }
inline double len2(const Vec3& a) { return std::sqrt(a.x * a.x + a.y * a.y); }
inline double dist3(const Vec3& a, const Vec3& b) {
  const Vec3 d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}
inline double clamp01(double v) { return std::clamp(v, 0.0, 1.0); }
inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
inline double wrapAngle(double a) { return std::atan2(std::sin(a), std::cos(a)); }

enum class Drive { FWD, RWD, AWD };
enum class Surface { Asphalt, Gravel, Dirt, Grass, Sand };

struct VehicleSpec {
  const char* code;
  const char* name;
  const char* body;
  Drive drive;
  double mass, wheelbase, track, frontShare, cgHeight;
  double torque, peakRpm, redline, finalDrive, wheelRadius, grip, brakeDecel;
  double gears[6];
  int gearCount;
  double dragArea, suspHz, damping, travel, maxSteerDeg, turboBar, offroad, awdFront;
  const char* unlock;
  const char* description;
};
struct WilayaInfo { int code; const char* nameAr; const char* nameFr; const char* aliases; };
struct EventInfo { const char* id; int wilaya; const char* type; const char* nameEn; const char* nameAr; int reward; bool stockClass; };

}  // namespace droub
