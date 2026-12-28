#include "utils/cameratremor.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

static void check(bool ok, const char* what) {
  if(ok)
    return;
  std::fprintf(stderr,"FAILED: %s\n",what);
  std::exit(1);
  }

static bool same(float a, float b) { return std::fabs(a-b)<0.001f; }

int main() {
  auto one = []() { return 1.f; };

  // DRAGON.MSB, S_RUNL
  const auto dragon = CameraTremor::event(1232348160,std::bit_cast<int32_t>(700.f),std::bit_cast<int32_t>(2.f),std::bit_cast<int32_t>(5.f));
  check(dragon.radius2==1e6f && dragon.duration==700.f && dragon.amplitude.x==2.f && dragon.amplitude.y==5.f && dragon.amplitude.z==2.f,"compiled script");
  const auto text = CameraTremor::event(1000,700,2,5);
  check(text.radius2==1e6f && text.duration==700.f && text.amplitude.y==5.f,"text script");

  CameraTremor t;
  t.add(dragon,1000.f*1000.f);
  t.tick(10,one);
  check(t.offset().length()==0.f,"out of radius");

  t.add(dragon,500.f*500.f);
  t.tick(70,one);
  check(same(t.offset().y,5.f*0.75f*0.9f),"fades with distance and time");
  t.tick(16,[]() { return 0.f; });
  check(t.offset().y<0,"goes up and down in turn");
  t.tick(700,one);
  check(t.offset().length()==0.f,"ends");

  // TROLL.MSB: radius is 10 kilometers
  const auto troll = CameraTremor::event(1399379109,std::bit_cast<int32_t>(700.f),std::bit_cast<int32_t>(2.f),std::bit_cast<int32_t>(5.f));
  t.add(troll,6000.f*6000.f);
  t.tick(10,one);
  check(t.offset().length()==0.f,"far troll");
  t.add(troll,3000.f*3000.f);
  t.tick(0,one);
  check(same(t.offset().y,5.f),"near troll");
  t.tick(350,one);
  t.add(dragon,0.f);
  t.tick(0,one);
  check(same(std::fabs(t.offset().x),2.f*0.75f),"second step makes it stronger, but not twice");

  std::printf("Camera tremor tests passed\n");
  return 0;
  }
