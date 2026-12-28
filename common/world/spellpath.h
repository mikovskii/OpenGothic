#pragma once

#include <Tempest/Point>
#include <algorithm>
#include <cmath>
#include <vector>

// The winding way of `TARGET SPLINE RANDOM` spells, Gothic2.exe 0x490140: the straight way is cut into equal steps,
// each step is turned by a random angle. The keys are made once, later only the end follows the target.
class SpellPath final {
  public:
    struct Shape {
      int   numKeys    = 0;
      int   numKeysVar = 0;
      float elevVar    = 0; // degrees
      float headVar    = 0;
      float distVar    = 0;
      };

    // `rnd` returns numbers in [0..1]
    template<class Rnd>
    static SpellPath mk(const Tempest::Vec3& from, const Tempest::Vec3& to, const Shape& s, Rnd&& rnd) {
      SpellPath   ret;
      const auto  way  = to-from;
      const float dist = way.length();
      if(dist<=0.f)
        return ret;

      const int   num  = std::max(1,int(float(s.numKeys)+rnd()*float(s.numKeysVar))+1);
      const float head = std::atan2(way.z,way.x);
      const float elev = std::asin(std::clamp(way.y/dist,-1.f,1.f));

      ret.length = dist;
      ret.keys.push_back(from);
      auto at = from;
      for(int i=0; i<num; ++i) {
        const float step = dist/float(num) + rnd()*s.distVar;
        const float e    = elev + toRad((2.f*rnd()-1.f)*s.elevVar);
        const float h    = head + toRad((2.f*rnd()-1.f)*s.headVar);
        at += Tempest::Vec3(std::cos(e)*std::cos(h), std::sin(e), std::cos(e)*std::sin(h))*step;
        if((at-from).length()>=dist)
          break;
        ret.keys.push_back(at);
        }
      return ret;
      }

    bool isEmpty() const { return keys.empty(); }

    // Point of the way after `passed` centimeters; the target, when the way is over.
    Tempest::Vec3 at(float passed, const Tempest::Vec3& target) const {
      if(keys.empty() || passed>=length)
        return target;
      const float t = std::max(0.f,passed)/length*float(keys.size());
      const int   i = std::min(int(t),int(keys.size())-1);
      const float a = t-float(i);
      const auto  p0 = key(i-1,target), p1 = key(i,target), p2 = key(i+1,target), p3 = key(i+2,target);
      return (p1*2.f + (p2-p0)*a + (p0*2.f-p1*5.f+p2*4.f-p3)*(a*a) + (p1*3.f-p0-p2*3.f+p3)*(a*a*a))*0.5f;
      }

  private:
    static float toRad(float a) { return a*float(M_PI)/180.f; }

    Tempest::Vec3 key(int i, const Tempest::Vec3& target) const {
      return i<int(keys.size()) ? keys[size_t(std::max(i,0))] : target;
      }

    std::vector<Tempest::Vec3> keys;
    float                      length = 0;
  };
