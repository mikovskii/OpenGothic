#include "graphics/randomfaceani.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

static void check(bool ok, const char* what) {
  if(ok)
    return;
  std::fprintf(stderr,"FAILED: %s\n",what);
  std::exit(1);
  }

int main() {
  // the numbers of blinking
  RandomFaceAni a{"R_EYESBLINK",0.15f,0.1f,3.8f,1.f,0.2f};
  std::vector<float> seq;
  size_t             at = 0;
  auto rnd = [&]() { return seq.at(at++); };

  seq = {0.5f};
  check(!a.tick(1000,rnd) && a.next==2901,"the first start is spread");
  check(!a.tick(2900,rnd) && at==1,       "nothing happens before the time");

  seq = {0.2f,0.f}; at = 0;
  check(a.tick(2901,rnd) && a.next==2901+2800,"long pause, the shortest");
  seq = {0.9f,1.f}; at = 0;
  check(a.tick(6000,rnd) && a.next==6000+4800,"long pause, the longest");
  seq = {0.1f,0.5f}; at = 0;
  check(a.tick(20000,rnd) && a.next==20000+150,"short pause");

  RandomFaceAni b{"R_FRIENDLY",0,1.f,0,1.f,0};
  seq = {0.f}; at = 0;
  b.tick(10,rnd);
  seq = {0.5f,0.f}; at = 0;
  check(b.tick(11,rnd) && b.next==12,"a negative pause does not stop the time");

  std::printf("Random face animation tests passed\n");
  return 0;
  }
