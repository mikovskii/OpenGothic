#include "graphics/pfx/globalwind.h"

#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>

static bool near(float a, float b) { return std::abs(a-b)<0.01f; }

int main() {
  GlobalWind::Settings s; // cycle 4 s, strength 70, turn 0.9 degrees per frame
  auto mid = [](){ return 0.5f; };

  // calm -> the strongest in 4 seconds -> calm
  GlobalWind w;
  float      peak = 0;
  assert(w.velocity().length()==0);
  for(int i=0; i<400; ++i) {
    w.tick(0.01f,s,mid);
    peak = std::max(peak,w.velocity().length());
    }
  const float max = 70.f*GlobalWind::FrameRate/1000.f;
  assert(near(w.velocity().length(),max) && near(peak,max));
  assert(w.velocity().y==0);
  // half of the full turn on average
  const float yaw = std::atan2(w.velocity().x,w.velocity().z)*180.f/3.14159265f;
  assert(std::abs(yaw-0.9f*GlobalWind::FrameRate*4.f*0.5f)<1.f);
  for(int i=0; i<400; ++i)
    w.tick(0.01f,s,mid);
  assert(w.velocity().length()<0.01f);

  // same way for any frame rate
  Tempest::Vec3 a, b;
  GlobalWind    wa, wb;
  for(int i=0; i<900; ++i) { wa.tick(1.f/300.f,s,mid); a += wa.velocity()*(1000.f/300.f); }
  for(int i=0; i<90;  ++i) { wb.tick(1.f/30.f, s,mid); b += wb.velocity()*(1000.f/30.f); }
  assert((a-b).length()<a.length()*0.05f);

  // weak gusts, if the last random number is above 0.7
  int        n = 0;
  GlobalWind weak;
  for(int i=0; i<400; ++i)
    weak.tick(0.01f,s,[&n](){ return (n++)%4==3 ? 0.8f : 0.5f; });
  assert(near(weak.velocity().length(),max*0.35f));

  // broken settings
  s.cycle = -10;
  GlobalWind bad;
  for(int i=0; i<100; ++i)
    bad.tick(0.1f,s,mid);
  assert(std::isfinite(bad.velocity().length()));
  std::puts("Particle wind tests passed");
  return 0;
  }
