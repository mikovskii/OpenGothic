#include "game/dialogshot.h"

#include <cassert>
#include <cmath>

int main() {
  // open space: over the shoulder, at the preferred side
  auto open = [](float) { return 200.f; };
  assert(DialogShot::pick(200, 1,0,open).angle== 45);
  assert(DialogShot::pick(200,-1,0,open).angle==-45);

  // wall behind the listener: profile
  auto behind = [](float a) { return std::fabs(a)<70 ? 60.f : 200.f; };
  assert(DialogShot::pick(200,1,0,behind).angle==75);

  // wall along one side: the other one
  auto left = [](float a) { return a>0 ? 40.f : 200.f; };
  assert(DialogShot::pick(200, 1,0,left).angle==-45);
  assert(DialogShot::pick(200,-1,0,left).angle==-45);

  // tight everywhere: the most free direction
  auto tight = [](float a) { return a==-75 ? 120.f : 50.f; };
  auto s = DialogShot::pick(200,1,0,tight);
  assert(s.angle==-75 && s.range==120);

  // current shot stays while it is good enough
  auto partial = [](float a) { return a==60 ? 150.f : 200.f; };
  assert(DialogShot::pick(200,1,60,partial).angle==60);
  auto blocked = [](float a) { return a==60 ? 100.f : 200.f; };
  assert(DialogShot::pick(200,1,60,blocked).angle==45);
  return 0;
  }
