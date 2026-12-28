#pragma once

#include <Tempest/Vec>

#include <algorithm>
#include <bit>
#include <cstdint>

// Shaking of the camera from *eventCamTremor of animations, same rules as in zCCamera::AddTremor (0x54b660).
class CameraTremor final {
  public:
    struct Event final {
      float         radius2  = 0; // square of the radius, centimeters
      float         duration = 0; // milliseconds
      Tempest::Vec3 amplitude;    // centimeters
      };

    // Compiled scripts keep floats and the square of the radius, text scripts keep plain integers.
    static Event event(int32_t radius, int32_t duration, int32_t side, int32_t up) {
      const bool  bin = radius>=0x30000000;
      auto        val = [bin](int32_t v) { return bin ? std::bit_cast<float>(v) : float(v); };
      const float r   = val(radius);
      return Event{bin ? r : r*r, val(duration), Tempest::Vec3(val(side),val(up),val(side))};
      }

    void add(const Event& e, float distance2) {
      // Original animates only the npc's next to the player; the radius of a troll is 10 kilometers.
      if(!(distance2<e.radius2) || distance2>MaxDistance*MaxDistance || e.duration<=0)
        return;
      const auto  a    = e.amplitude*(1.f-distance2/e.radius2);
      const float fade = 1.f/e.duration;
      if(strength<=0) {
        amplitude = a;
        strength  = 1;
        decay     = fade;
        return;
        }
      amplitude = Tempest::Vec3(std::max(amplitude.x,a.x),std::max(amplitude.y,a.y),std::max(amplitude.z,a.z));
      strength  = (strength+1.f)*0.5f;
      decay     = std::max(decay,fade);
      }

    // rnd returns [0..1]
    template<class Rnd>
    void tick(uint64_t dt, Rnd&& rnd) {
      if(strength<=0)
        return;
      strength -= float(dt)*decay;
      if(strength<=0) {
        *this = CameraTremor();
        return;
        }
      time += dt;
      if(time>=Period || !started) {
        time    = 0;
        started = true;
        up      = !up;
        dir     = Tempest::Vec3(rnd()*2.f-1.f, up ? rnd() : rnd()-1.f, rnd()*2.f-1.f);
        }
      }

    Tempest::Vec3 offset() const {
      return Tempest::Vec3(amplitude.x*dir.x,amplitude.y*dir.y,amplitude.z*dir.z)*strength;
      }

    static constexpr float    MaxDistance = 4500;
    static constexpr uint64_t Period      = 16; // a new direction not more often, than 60 times per second

  private:
    Tempest::Vec3 amplitude = {};
    Tempest::Vec3 dir       = {};
    float         strength  = 0;
    float         decay     = 0;
    uint64_t      time      = 0;
    bool          up        = false;
    bool          started   = false;
  };
