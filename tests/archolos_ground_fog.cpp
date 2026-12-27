#undef NDEBUG
#include <cassert>
#include <cmath>

#include "world/groundfog.h"

using Tempest::Vec3;

static void quad(GroundFogMap& m, float x0, float z0, float x1, float z1, float y) {
  m.addTriangle({x0,y,z0},{x1,y,z0},{x1,y,z1});
  m.addTriangle({x0,y,z0},{x0,y,z1},{x1,y,z1}); // the other winding
  }

int main() {
  // thick at dawn, almost none by day, more after the rain
  auto at = [](int h, int m = 0, float wet = 0) { return FogState::groundDensity(gtime(4,h,m),wet); };
  assert(at(6)==1 && at(13)==0 && at(17,59)==0 && at(2)>0.3f && at(2)<at(4) && at(8)<at(7) && at(8)>at(10));
  assert(at(13,0,1)>0.4f && at(6,0,1)==1);
  assert(std::abs(at(23,59)-at(0))<0.01f);

  // plain at 1000 with a hollow at 0, a tower in the middle, nothing beyond x=40000
  GroundFogMap map({0,0,0},{60000,0,40000});
  quad(map,0,0,40000,40000,0);
  quad(map,0,0,16000,40000,1000);
  quad(map,30000,20000,30900,20900,3000);
  map.addTree({35000,0,10000});
  map.addTree({35100,0,10100});
  map.addTree({35200,0,10200});
  const auto cells = map.build();
  auto cell = [&](float x, float z) {
    return cells[size_t((z-map.origin.y)/map.cell)*map.w + size_t((x-map.origin.x)/map.cell)];
    };
  assert(cells.size()==size_t(map.w)*map.h);
  assert(std::abs(cell(4000,20000).height-1000)<1);
  assert(std::abs(cell(30400,20400).height)<1);             // the tower doesn't lift the fog
  assert(cell(18500,20000).density>cell(38000,30000).density); // at the foot of the hill
  assert(cell(35000,10000).density>cell(35000,30000).density+0.3f);
  assert(cell(55000,20000).density==0);

  // zone of ARCHOLOS_MAINLAND
  FogZone z;
  z.min           = {-54796,-5589,-81092};
  z.max           = {-38796,10410,-65092};
  z.range         = 5000;
  z.inner         = 0.69f;
  z.color         = {0.5f,0.5f,0.25f};
  z.fadeOutSky    = true;
  z.overrideColor = true;
  FogState s;
  s.addZones({z},{-46796,2410,-73092});
  assert(std::abs(s.zone-1.5f/5000)<1e-6f && s.sky==1 && s.colored==1 && std::abs(s.color.z-0.25f)<1e-5f);
  s.addZones({z},{-39500,2410,-73092});
  assert(s.zone>0 && s.zone<1.5f/5000 && s.sky<1 && s.colored==1);
  FogZone gray = z;
  gray.fadeOutSky = gray.overrideColor = false;
  s.addZones({gray},{-46796,2410,-73092});
  assert(s.zone>0 && s.zone<0.1f/1000 && s.sky==0 && s.colored==0);
  s.addZones({z},{0,0,0});
  assert(s.zone==0 && s.sky==0 && s.colored==0 && s.color.x==1);
  return 0;
  }
