#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>

#include "world/rain.h"

static bool near(float a, float b) { return std::abs(a-b)<0.0001f; }

int main() {
  assert(near(Rain::skyTime(gtime(3,12,0)),0.f));
  assert(near(Rain::skyTime(gtime(3,18,0)),0.25f));
  assert(near(Rain::skyTime(gtime(3,0,0)), 0.5f));
  assert(near(Rain::skyTime(gtime(3,6,0)), 0.75f));

  // Wld_SetTime keeps the day, scripts add 24 hours for the next one
  assert(gtime(5,7,22).day()==5);
  assert(gtime(5,8+24,0)==gtime(6,8,0));

  // SQ515 and the last battle: the rain ends "now", then the script turns the clock back into it
  Rain q;
  q.start(Rain::skyTime(gtime(5,9,0)),1.f,2*Rain::Hour);
  assert(!q.isRaining(Rain::skyTime(gtime(5,9,0))) && q.isRaining(Rain::skyTime(gtime(5,7,22))));
  q.start(Rain::skyTime(gtime(9,20,30)),1.f,99999*Rain::Hour);
  assert(q.isRaining(Rain::skyTime(gtime(9,18,45))));

  // a new world: rain from 16:30 till 18:00
  Rain r;
  assert(!r.isRaining(Rain::skyTime(gtime(0,16,0))));
  assert( r.isRaining(Rain::skyTime(gtime(0,17,0))));
  assert(!r.isRaining(Rain::skyTime(gtime(0,18,5))));

  // planned only when the time passes noon
  int  calls = 0;
  auto half  = [&](){ ++calls; return 0.5f; };
  r.tick(0.3f,  half);
  r.tick(0.999f,half);
  assert(calls==0);
  r.tick(0.001f,half);
  r.tick(0.002f,half);
  assert(calls==2);
  assert(!r.isRaining(0.49f) && r.isRaining(0.53f) && !r.isRaining(0.58f));
  assert(near(r.weight(0.5f+0.072f*0.1f),0.5f) && near(r.weight(0.536f),1.f));

  // the longest and latest rain ends at noon
  r.tick(0.999f,half);
  r.tick(0.f,[](){ return 1.f; });
  assert(near(r.weight(0.979f),1.f) && near(r.weight(1.f),0.f));

  // StartRainNow of the mod
  r.start(0.4f,0.f,9*Rain::Hour);
  assert(!r.isRaining(0.4f) && r.isRaining(0.5f) && !r.isRaining(0.79f));
  r.start(0.4f,0.5f,0.1f);
  assert(near(r.weight(0.4f),1.f) && near(r.weight(0.35f),0.f));
  r.start(0.4f,0.f,0.f);
  assert(!r.isRaining(0.4f) && !r.isRaining(0.41f));

  // SetRainLightning works till the next StartRainNow, bolts need a half of the full rain
  r.start(0.4f,0.f,0.5f);
  r.setLightning(true);
  assert(!r.isLightning(0.41f) && r.isRaining(0.44f) && !r.isLightning(0.44f) && r.isLightning(0.6f));
  r.start(0.4f,0.f,0.5f);
  assert(!r.isLightning(0.6f));

  // the ground is soaked in a quarter of an hour and dries in two hours after the rain
  r.start(0.4f,0.f,0.1f);
  assert(near(r.wetness(0.39f),0.f) && near(r.wetness(0.4f+Rain::Hour*0.125f),0.5f) && near(r.wetness(0.45f),1.f));
  // puddles come later than the wet ground and stay longer
  assert(near(r.puddles(0.39f),0.f) && near(r.puddles(0.4f+Rain::Hour*0.1f),0.f) && near(r.puddles(0.4f+Rain::Hour*0.65f),0.5f));
  assert(near(r.puddles(0.5f),1.f) && near(r.puddles(0.5f+Rain::Hour*1.5f),0.5f) && near(r.puddles(0.5f+Rain::Hour*3.1f),0.f));
  assert(near(r.wetness(0.5f+Rain::Hour),0.5f) && near(r.wetness(0.5f+Rain::Hour*2.1f),0.f));
  r.start(0.4f,0.f,0.f);
  assert(near(r.wetness(0.4f),0.f) && near(r.wetness(0.41f),0.f));

  // planned rains have lightning since the fourth one
  Rain p;
  for(int day=0; day<5; ++day) {
    p.tick(0.999f,[](){ return 0.7f; });
    p.tick(0.f,   [](){ return 0.7f; });
    assert(p.isLightning(0.74f)==(day>=3));
    }
  std::puts("rain ok");
  return 0;
  }
