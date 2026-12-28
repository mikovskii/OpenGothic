#undef NDEBUG
#include <cassert>

#include "world/spellpath.h"

using namespace Tempest;

int main() {
  const Vec3 from(100,50,0), to(1600,50,0);
  assert((SpellPath().at(10,to)-to).length()<0.01f);

  // SPELLFX_WATERFIST_ABYSS
  const SpellPath::Shape fx = {4,2,5,10,0};

  // no turn: a straight line
  const auto line = SpellPath::mk(from,to,fx,[]{ return 0.5f; });
  for(float w=0; w<=1500; w+=50) {
    const auto p = line.at(w,to);
    assert(std::abs(p.y-50.f)<0.1f && std::abs(p.z)<0.1f);
    }

  // the largest turn: goes aside, but not more than the angles allow, and always ends at the target
  const auto side = SpellPath::mk(from,to,fx,[]{ return 1.f; });
  float maxZ = 0;
  auto  prev = side.at(0,to);
  assert((prev-from).length()<0.01f);
  for(float w=0; w<=1500; w+=10) {
    const auto p = side.at(w,to);
    maxZ = std::max(maxZ,std::abs(p.z));
    assert((p-prev).length()<60.f); // no jumps
    prev = p;
    }
  assert(maxZ>100.f && maxZ<1500.f*std::sin(12.f*float(M_PI)/180.f));

  // the target moves: the end follows it
  const Vec3 moved(1500,50,400);
  assert((side.at(1500,moved)-moved).length()<0.01f);
  assert((side.at(0,moved)-from).length()<0.01f);

  // nothing to fly
  assert(SpellPath::mk(from,from,fx,[]{ return 1.f; }).isEmpty());
  return 0;
  }
