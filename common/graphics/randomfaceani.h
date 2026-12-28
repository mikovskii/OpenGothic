#pragma once

#include <algorithm>
#include <cstdint>
#include <string>

// Face animation, that starts by itself, see Mdl_ApplyRandomFaceAni. Gothic2.exe 0x5a72d0:
// after each start the pause is 'max', and with the probability 'probMin' it is 'min'. In seconds.
struct RandomFaceAni {
  std::string name;
  float       min = 0, minVar = 0;
  float       max = 0, maxVar = 0;
  float       probMin = 0;
  uint64_t    next    = 0; // 0 while the npc is not active

  // 'rnd' gives a value from 0 to 1; returns true, when the animation has to start
  template<class Rnd>
  bool tick(uint64_t now, Rnd rnd) {
    if(next==0) {
      // Gothic 2 starts with the same delay for everyone; spread it, to not blink all at once
      next = now + 1 + toMs(max*rnd());
      return false;
      }
    if(now<next)
      return false;
    const bool  shortly = rnd()<probMin;
    const float mid     = shortly ? min    : max;
    const float var     = shortly ? minVar : maxVar;
    next = now + std::max<uint64_t>(toMs(mid + (rnd()*2.f-1.f)*var),1);
    return true;
    }

  static uint64_t toMs(float sec) { return sec>0 ? uint64_t(sec*1000.f) : 0; }
  };
