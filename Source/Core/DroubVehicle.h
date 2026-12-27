#pragma once
// Complete vehicle simulation. The Unreal pawn feeds it ground heights and draws the result.
#include "DroubTypes.h"

namespace droub {

struct Inputs {
  double throttle = 0, brake = 0, steer = 0;  // steer: -1 left, +1 right
  bool handbrake = false, boost = false;
};
struct GroundSample { double z = 0; Surface surface = Surface::Asphalt; bool hit = true; };
struct Assists { bool abs = true, tractionControl = true, automatic = true; };

inline double surfaceGrip(Surface s, double wetness, double offroad) {
  double dry = 1.0, loose = 0.0;
  switch (s) {
    case Surface::Asphalt: break;
    case Surface::Gravel: dry = 0.62; loose = 1; break;
    case Surface::Dirt: dry = 0.58; loose = 1; break;
    case Surface::Grass: dry = 0.45; loose = 1; break;
    case Surface::Sand: dry = 0.40; loose = 1; break;
  }
  dry += loose * offroad * 0.25;
  return dry * lerp(1.0, loose > 0 ? 0.80 : 0.65, clamp01(wetness));
}

// Short, bounded power increase. It never sets the speed directly.
struct ArcadeBoost {
  double charge = 1.0;
  bool allowed = true, active = false;
  void step(double dt, bool pressed, bool engineOn) {
    active = pressed && allowed && engineOn && charge > 0.0;
    charge = clamp01(charge + (active ? -dt / 3.0 : dt / 20.0));
  }
  double multiplier() const { return active ? 1.25 : 1.0; }
};

class VehicleSim {
 public:
  explicit VehicleSim(const VehicleSpec& s) : spec_(&s) { rpm = 0; }

  // World state
  Vec3 pos;              // centre of gravity
  double yaw = 0, pitch = 0, roll = 0;
  double vLong = 0, vLat = 0, vz = 0, yawRate = 0, pitchRate = 0, rollRate = 0;
  // Drivetrain
  bool engineOn = false, blowOff = false;
  double rpm = 0, turboBar = 0, starter = 0;
  int gear = 1;          // -1 reverse, 0 neutral, 1..n
  double steerAngle = 0;
  Assists assists;
  ArcadeBoost arcade;
  // Per wheel telemetry: FL, FR, RL, RR
  double load[4] = {}, slip[4] = {}, compression[4] = {};
  Surface wheelSurface[4] = {};
  double throttleUsed = 0, brakeUsed = 0, lastAccel = 0;

  const VehicleSpec& spec() const { return *spec_; }
  double speed() const { return std::hypot(vLong, vLat); }
  double speedKmh() const { return speed() * 3.6; }
  bool reversing() const { return gear < 0; }
  Vec3 forward() const { return {std::cos(yaw), std::sin(yaw), 0}; }
  Vec3 right() const { return {-std::sin(yaw), std::cos(yaw), 0}; }

  void toggleIgnition() {
    engineOn = !engineOn;
    starter = engineOn ? 0.7 : 0.0;
    if (!engineOn) { turboBar = 0; arcade.active = false; }
  }
  void shift(int dir) {
    if (shiftTimer_ > 0) return;
    const int g = std::clamp(gear + dir, -1, spec_->gearCount);
    if (g < 0 && vLong > 2) return;
    if (g != gear) { gear = g; shiftTimer_ = 0.18; }
  }
  // Largest steering angle a full keyboard press gives at this speed.
  double steerLimit() const {
    return std::min(spec_->maxSteerDeg * 0.0174533, 0.055 + std::atan(1.35 * spec_->wheelbase * 9.81 * spec_->grip / std::max(9.0, vLong * vLong)));
  }
  double restHeight() const { return spec_->wheelRadius + spec_->cgHeight; }

  Vec3 wheelOffset(int i) const {
    const double a = spec_->wheelbase * (1 - spec_->frontShare), b = spec_->wheelbase * spec_->frontShare;
    return {i < 2 ? a : -b, (i % 2 ? 0.5 : -0.5) * spec_->track, 0};
  }
  Vec3 wheelWorld(int i) const {
    const Vec3 o = wheelOffset(i);
    return pos + forward() * o.x + right() * o.y;
  }
  void place(const Vec3& groundPoint, double yawRadians) {
    pos = groundPoint; pos.z += restHeight();
    yaw = yawRadians;
    pitch = roll = vLong = vLat = vz = yawRate = pitchRate = rollRate = 0;
    if (gear < 1) gear = 1;
  }
  // World-space velocity helpers used by collision response.
  Vec3 velocity() const { return forward() * vLong + right() * vLat; }
  void setVelocity(const Vec3& v) { vLong = dot2(v, forward()); vLat = dot2(v, right()); }
  // Removes the velocity into a surface and rubs off some of the rest.
  double collide(const Vec3& normal) {
    const double nl = std::max(1e-6, len2(normal));
    const Vec3 n{normal.x / nl, normal.y / nl, 0};
    Vec3 v = velocity();
    const double into = -dot2(v, n);
    if (into <= 0) return 0;
    v = (v + n * (into * 1.15)) * 0.985;
    setVelocity(v);
    yawRate *= 0.6;
    return into;
  }

  void step(double frameDt, const Inputs& raw, const GroundSample (&ground)[4], double wetness) {
    blowOff = false;
    double remaining = std::clamp(frameDt, 0.0, 0.1);
    while (remaining > 1e-9) {
      const double dt = std::min(remaining, 1.0 / 240.0);
      substep(dt, raw, ground, wetness);
      remaining -= dt;
    }
  }

 private:
  const VehicleSpec* spec_;
  double shiftTimer_ = 0, prevThrottle_ = 0;

  double ratio() const {
    if (gear == 0) return 0;
    return (gear < 0 ? -spec_->gears[0] : spec_->gears[gear - 1]) * spec_->finalDrive;
  }
  double torqueAt(double r) const {
    if (r > spec_->redline) return 0;
    const double t = (r - spec_->peakRpm) / spec_->peakRpm;
    return spec_->torque * std::max(0.25, 1.0 - 0.55 * t * t);
  }

  void substep(double dt, const Inputs& raw, const GroundSample (&ground)[4], double wetness) {
    const VehicleSpec& s = *spec_;
    double throttle = clamp01(raw.throttle), brake = clamp01(raw.brake);

    // Automatic mode: hold S at a standstill to reverse, W to go forward again.
    if (assists.automatic) {
      if (gear >= 0 && brake > 0.1 && throttle < 0.05 && vLong < 0.4 && engineOn) gear = -1;
      else if (gear < 0 && throttle > 0.1 && brake < 0.05 && vLong > -0.4) gear = 1;
      if (gear == 0) gear = 1;
      if (gear < 0) std::swap(throttle, brake);
    }
    throttleUsed = throttle; brakeUsed = brake;

    // Steering: less lock at speed, finite steering rate.
    const double lock = s.maxSteerDeg * 0.0174533, limit = steerLimit();
    // Countersteer keeps extra lock when the car is already sliding.
    const double slide = std::abs(vLong) > 4 ? std::abs(std::atan2(vLat, std::abs(vLong))) : 0;
    const double target = std::clamp(raw.steer, -1.0, 1.0) * std::min(lock, limit + slide);
    steerAngle += std::clamp(target - steerAngle, -3.2 * dt, 3.2 * dt);

    // Engine, turbo, gearbox
    if (starter > 0) starter = std::max(0.0, starter - dt);
    const bool running = engineOn && starter <= 0;
    arcade.step(dt, raw.boost, running);
    const double wheelRpm = std::abs(vLong / s.wheelRadius * ratio()) * 9.5493;
    const double idle = 850;
    if (shiftTimer_ > 0) shiftTimer_ -= dt;
    double targetRpm = 0;
    if (starter > 0) targetRpm = 260;
    else if (running) {
      const double launch = idle + throttle * std::max(700.0, s.peakRpm * 0.6);
      targetRpm = gear == 0 ? idle + throttle * (s.redline - idle) : std::max({idle, wheelRpm, std::min(launch, s.redline)});
      if (gear != 0 && speed() < 0.5 && raw.handbrake) targetRpm = idle + throttle * (s.redline - idle);
    }
    rpm += (targetRpm - rpm) * std::min(1.0, dt * (running ? 14.0 : 4.0));
    if (assists.automatic && gear > 0 && shiftTimer_ <= 0 && running) {
      const double up = s.redline * lerp(0.62, 0.94, throttle);
      if (wheelRpm > up && gear < s.gearCount) { ++gear; shiftTimer_ = 0.22; }
      else if (gear > 1) {
        const double lower = wheelRpm * s.gears[gear - 2] / s.gears[gear - 1];
        if (lower < s.redline * lerp(0.38, 0.80, throttle)) { --gear; shiftTimer_ = 0.12; }
      }
    }
    if (s.turboBar > 0) {
      const double spool = running ? throttle * clamp01((rpm - 1200) / std::max(500.0, s.peakRpm * 0.8 - 1200)) : 0;
      turboBar += (spool * s.turboBar - turboBar) * std::min(1.0, dt * (spool * s.turboBar > turboBar ? 2.2 : 7.0));
      if (prevThrottle_ > 0.5 && throttle < 0.2 && turboBar > s.turboBar * 0.4) blowOff = true;
    }
    prevThrottle_ = lerp(prevThrottle_, throttle, std::min(1.0, dt * 12));
    double drive = 0;
    if (running && gear != 0 && shiftTimer_ <= 0) {
      const double air = s.turboBar > 0 ? 0.6 + 0.4 * turboBar / s.turboBar : 1.0;
      drive = throttle * torqueAt(std::max(rpm, wheelRpm)) * air * arcade.multiplier() * ratio() * 0.88 / s.wheelRadius;
      if (throttle < 0.05) drive -= std::clamp(vLong, -1.0, 1.0) * s.torque * 0.10 * std::abs(ratio()) / s.wheelRadius;
    }

    // Suspension and per wheel forces
    const double k = std::pow(6.28319 * s.suspHz, 2) * s.mass / 4;
    const double c = 2 * s.damping * std::sqrt(k * s.mass / 4);
    const double antiRoll = 1.4;
    double fx = 0, fy = 0, mz = 0, fz = 0, mPitch = 0, mRoll = 0, slopeX = 0, slopeY = 0;
    int grounded = 0;
    const double g = 9.81;
    double mu[4];
    for (int i = 0; i < 4; ++i) {
      const Vec3 o = wheelOffset(i);
      const double cornerZ = pos.z + o.x * pitch - o.y * roll;
      const double cornerV = vz + o.x * pitchRate - o.y * rollRate;
      const double sag = s.mass * g / 4 / k;
      const double comp = ground[i].hit ? ground[i].z + restHeight() + sag - cornerZ : -1;
      compression[i] = std::clamp(comp, 0.0, s.travel + sag);
      double n = 0;
      if (comp > 0) {
        const double share = (i < 2 ? s.frontShare : 1 - s.frontShare) * 2;  // stiffer at the heavy end
        n = share * (k * comp - c * cornerV);
        if (comp > sag + s.travel) n += 6 * k * (comp - sag - s.travel);
        n = std::clamp(n, 0.0, s.mass * g * 2.5);
      }
      load[i] = n;
      wheelSurface[i] = ground[i].surface;
      mu[i] = s.grip * surfaceGrip(ground[i].surface, wetness, s.offroad);
      if (n > 0) ++grounded;
      fz += n;
      mPitch += o.x * n;
      mRoll -= o.y * n;
    }
    if (grounded == 4) {
      slopeX = ((ground[0].z + ground[1].z) - (ground[2].z + ground[3].z)) / 2 / s.wheelbase;
      slopeY = ((ground[1].z + ground[3].z) - (ground[0].z + ground[2].z)) / 2 / s.track;
      slopeX = std::clamp(slopeX, -0.6, 0.6); slopeY = std::clamp(slopeY, -0.6, 0.6);
    }
    const double frontDrive = s.drive == Drive::FWD ? 1.0 : s.drive == Drive::RWD ? 0.0 : s.awdFront;
    const double totalN = std::max(1.0, load[0] + load[1] + load[2] + load[3]);
    for (int i = 0; i < 4; ++i) {
      if (load[i] <= 0) { slip[i] = 0; continue; }
      const Vec3 o = wheelOffset(i);
      const bool front = i < 2;
      const double d = front ? steerAngle : 0;
      const double wx = vLong - yawRate * o.y, wy = vLat + yawRate * o.x;
      const double wl = wx * std::cos(d) + wy * std::sin(d), wt = -wx * std::sin(d) + wy * std::cos(d);
      const double cap = mu[i] * load[i];
      const double dirL = std::clamp(wl / 0.25, -1.0, 1.0);
      double want = drive * (front ? frontDrive : 1 - frontDrive) / 2;
      const double brakeWant = brake * s.brakeDecel * s.mass * load[i] / totalN;
      double lateralScale = 1, longF = want;
      slip[i] = 0;
      const double alpha = std::atan2(wt, std::abs(wl) + 0.8);
      // Traction control leaves grip for cornering when the tyre is already working sideways.
      const double tcCap = cap * (0.92 - 0.62 * std::min(1.0, std::abs(alpha) * 9));
      if (std::abs(want) > (assists.tractionControl ? tcCap : 0.92 * cap)) {
        if (assists.tractionControl) longF = std::copysign(tcCap, want);
        else { longF = std::copysign(0.86 * cap, want); lateralScale = 0.45; slip[i] = std::min(2.0, std::abs(want) / cap); }
      }
      if (brakeWant > 0) {
        if (brakeWant <= 0.95 * cap || assists.abs) longF -= dirL * std::min(brakeWant, 0.95 * cap);
        else { longF -= dirL * 0.80 * cap; lateralScale = 0.3; slip[i] = 1; }
      }
      if (raw.handbrake && !front) {
        longF = -dirL * 0.75 * cap; lateralScale = 0.35;
        if (std::abs(wl) > 2) slip[i] = 1;
      }
      longF -= dirL * 0.013 * load[i];  // rolling resistance
      longF = std::clamp(longF, -cap, cap);
      double lat = -cap * std::sin(1.45 * std::atan(9.5 * alpha)) * lateralScale;
      lat = std::copysign(std::min(std::abs(lat), std::abs(wt) * load[i] / g / dt * 0.5), lat);
      lat *= std::sqrt(std::max(0.08, 1 - std::pow(longF / std::max(1.0, cap), 2)));
      if (std::abs(alpha) > 0.16 && std::abs(wt) > 1.5) slip[i] = std::max(slip[i], std::min(1.5, std::abs(alpha) * 3));
      const double bx = longF * std::cos(d) - lat * std::sin(d), by = longF * std::sin(d) + lat * std::cos(d);
      fx += bx; fy += by;
      mz += o.x * by - o.y * bx;
    }
    fx -= 0.5 * 1.2 * s.dragArea * vLong * std::abs(vLong);
    const double prevLong = vLong;
    const double ax = fx / s.mass - g * slopeX * (grounded == 4), ay = fy / s.mass - g * slopeY * (grounded == 4);
    vLong += (ax + yawRate * vLat) * dt;
    vLat += (ay - yawRate * vLong) * dt;
    // Brakes and friction stop the car; they never push it backwards.
    const bool holding = brake > 0.05 || raw.handbrake || (std::abs(drive) < 1 && std::abs(slopeX) < 0.02);
    if (holding && std::abs(vLong) < 0.12 && std::abs(ax * dt) < 0.12 && std::abs(drive) < s.mass * 0.4) { vLong = 0; vLat *= 0.8; }
    lastAccel = (vLong - prevLong) / dt;
    // Stability help works with traction control and stays within the available grip.
    if (assists.tractionControl && !raw.handbrake && grounded >= 3 && speed() > 5) {
      const double ref = vLong * std::tan(steerAngle) / (s.wheelbase * (1 + vLong * vLong * 0.0022));
      const double most = 0.9 * 9.81 * (mu[0] + mu[3]) / 2 / std::max(5.0, speed());
      const double excess = yawRate - std::clamp(ref, -most, most);
      if (excess * yawRate > 0) mz -= std::clamp(excess * 4.0, -1.0, 1.0) * 0.30 * mu[3] * s.mass * g * s.track;
    }
    const double iz = s.mass * s.wheelbase * s.wheelbase * s.frontShare * (1 - s.frontShare) * 1.15;
    yawRate += mz / iz * dt;
    yawRate *= std::exp(-dt * (speed() < 1 ? 6.0 : 0.35));

    // Body heave, pitch and roll give the visible weight transfer.
    vz += (fz / s.mass - g) * dt;
    const double ip = s.mass * std::pow(0.27 * (s.wheelbase + 1.4), 2), ir = s.mass * std::pow(0.36 * s.track, 2);
    // Balance the static pitch moment so a level car stays level.
    pitchRate += (mPitch + fx * s.cgHeight) / ip * dt;
    rollRate += (mRoll - fy * s.cgHeight) / ir * dt;
    rollRate -= antiRoll * (k * s.track * s.track / 4) / ir * (roll - rollGround(ground)) * dt;
    pos.z += vz * dt;
    pitch = std::clamp(pitch + pitchRate * dt, -0.7, 0.7);
    roll = std::clamp(roll + rollRate * dt, -0.7, 0.7);
    yaw = wrapAngle(yaw + yawRate * dt);
    const Vec3 v = velocity();
    pos.x += v.x * dt; pos.y += v.y * dt;
  }
  double rollGround(const GroundSample (&q)[4]) const {
    if (!(q[0].hit && q[1].hit && q[2].hit && q[3].hit)) return 0;
    return ((q[0].z + q[2].z) - (q[1].z + q[3].z)) / 2 / spec_->track;
  }
};

}  // namespace droub
