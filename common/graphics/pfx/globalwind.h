#pragma once

#include <Tempest/Point>

#include <algorithm>
#include <cmath>
#include <cstdint>

/// Wind of the world for particles with flockMode "WIND", Gothic2.exe 0x5ea210.
/// Strength grows from zero to the maximum of the gust and back, direction turns while the wind blows.
class GlobalWind final {
  public:
    struct Settings final {
      float cycle    = 4,    cycleVar    = 2;    // seconds
      float strength = 70,   strengthVar = 40;
      float angle    = 0.9f, angleVar    = 0.8f; // degrees per frame
      };

    // The original engine moves particles once per frame, whatever the frame rate is.
    static constexpr float FrameRate = 30.f;

    /// rnd returns values in [0..1]
    template<class Rnd>
    void tick(float dt, const Settings& s, Rnd&& rnd) {
      if(next) {
        next   = false;
        length = vary(s.cycle,   s.cycleVar,   rnd());
        power  = vary(s.strength,s.strengthVar,rnd());
        turn   = vary(s.angle,   s.angleVar,   rnd());
        if(rnd()>0.7f) {
          power *= 0.35f;
          turn  *= 0.35f;
          }
        length = std::max(length,0.1f);
        }

      phase += dt*dir;
      if(phase>=length) {
        phase = length;
        dir   = -1;
        }
      else if(phase<=0) {
        phase = 0;
        dir   = 1;
        next  = true;
        }

      const float pi = 3.14159265f;
      const float k  = 0.5f - 0.5f*std::cos(pi*phase/length);
      yaw = std::fmod(yaw + turn*k*dt*FrameRate*pi/180.f, 2.f*pi);
      vel = Tempest::Vec3(std::sin(yaw),0,std::cos(yaw))*(power*k*FrameRate/1000.f);
      }

    /// per millisecond, to be multiplied by flockStrength
    const Tempest::Vec3& velocity() const { return vel; }

  private:
    static float vary(float base, float var, float rnd) { return base + var*(rnd-0.5f); }

    float         length = 1, power = 0, turn = 0;
    float         phase  = 0, dir   = 1, yaw  = 0;
    bool          next   = true;
    Tempest::Vec3 vel;
  };
