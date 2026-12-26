// Frame pacing of the FPS limit.
#include "../common/utils/framelimiter.h"

#include <cassert>
#include <cmath>
#include <cstdio>

using namespace std::chrono;

static double run(FrameLimiter& l, FrameLimiter::Clock::time_point& now, nanoseconds work, int frames, int cap=0) {
  const auto begin = now;
  for(int i=0; i<frames; ++i) {
    now += work;
    now  = std::max(now,l.next(now,cap));
    }
  return frames/duration<double>(now-begin).count();
  }

int main() {
  auto         now = FrameLimiter::Clock::time_point(hours(1));
  FrameLimiter l;
  l.setLimit(60);
  run(l,now,milliseconds(5),2);
  assert(std::abs(run(l,now,milliseconds(5),600)-60)<0.05);

  // slower than the limit: no waiting
  assert(std::abs(run(l,now,milliseconds(25),100)-40)<0.05);

  // one late frame doesn't lower the rate, a long pause isn't caught up by a burst
  run(l,now,milliseconds(5),2);
  auto a = now;
  run(l,now,milliseconds(20),1);
  run(l,now,milliseconds(5), 1);
  assert(std::abs(duration<double>(now-a).count()-2.0/60)<0.0001);
  now += seconds(3);
  run(l,now,milliseconds(5),1);
  a = now;
  run(l,now,milliseconds(5),6);
  assert(now-a>=milliseconds(99));

  // menus are limited even without a limit of the player
  l.setLimit(0);
  assert(run(l,now,milliseconds(5),100)>199);
  run(l,now,milliseconds(5),2,60);
  assert(std::abs(run(l,now,milliseconds(5),600,60)-60)<0.05);
  l.setLimit(30);
  run(l,now,milliseconds(5),2,60);
  assert(std::abs(run(l,now,milliseconds(5),300,60)-30)<0.05);
  std::puts("frame limiter ok");
  return 0;
  }
