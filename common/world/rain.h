#pragma once

#include <algorithm>
#include <cstdint>

#include "game/gametime.h"

// Rain schedule of zCSkyControler_Outdoor in Gothic 2, one per world. Times are parts of a day counted from noon.
// There is no picture or sound of rain, only the state that scripts ask for.
class Rain final {
  public:
    static constexpr float Hour = 0.042f; // rounded in the original game as well

    static float skyTime(gtime t) {
      constexpr int64_t day = 24*60*60*1000;
      return float(double((t.timeInDay().toInt()+day/2)%day)/double(day));
      }

    // 'random' returns [0..1]. Rain is planned at noon, once per day.
    template<class F>
    void tick(float now, F&& random) {
      const float last = prev;
      prev = now;
      if(last-now<=0.95f || now>=0.02f)
        return;
      begin = std::min(random(),1.f-Hour);
      end   = std::min(begin+Hour+random()*0.06f,1.f);
      }

    // 'passed' is the part of the rain that is already over. Zero duration stops the rain.
    void start(float now, float passed, float duration) {
      passed   = std::clamp(passed,  0.f,1.f);
      duration = std::clamp(duration,0.f,1.f);
      begin    = std::clamp(now-passed*duration,      0.f,1.f);
      end      = std::clamp(now+(1.f-passed)*duration,0.f,1.f);
      }

    float weight(float now) const {
      if(end<=begin || now<begin || now>end)
        return 0;
      const float t = (now-begin)/(end-begin);
      return std::min({t*5.f,(1.f-t)*5.f,1.f});
      }

    bool isRaining(float now) const { return weight(now)>0.3f; }

    template<class T>
    void load(T& fin)        { fin.read(begin,end,prev);  }
    template<class T>
    void save(T& fout) const { fout.write(begin,end,prev); }

  private:
    float begin = 0.187f;
    float end   = 0.25f;
    float prev  = 0;
  };
