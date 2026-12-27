#include "rainfx.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "graphics/sceneglobals.h"
#include "graphics/shaders.h"
#include "physics/dynamicworld.h"

using namespace Tempest;

static const size_t MaxDrops     = 2048;
static const int    MaxRays      = 24;      // per frame
static const int    GridSize     = 128;
static const float  CellSize     = 40.f;
static const float  Radius       = 1800.f;
static const float  Top          = 1000.f;  // over the camera
static const float  Bottom       = -1000.f;
static const float  SkyHeight    = 15000.f;
static const float  Speed        = 1500.f;  // per second
static const float  DropLength   = 230.f;
static const size_t MaxEaves     = 512;
static const int    EaveRays     = 10;      // per frame, about
static const float  EaveRadius   = 1400.f;
static const float  EaveHeight   = 170.f;   // lower things are tables and fences
static const float  Gravity      = 981.f;
static const float  DropWidth    = 8.f;     // of the texture, the streak itself is ten times thinner

RainFx::RainFx(const SceneGlobals& scene) : scene(scene) {
  }

void RainFx::init(Batch& b, std::string_view tex) {
  if(b.pso!=nullptr)
    return;
  b.mat.tex   = Resources::loadTexture(tex);
  b.mat.alpha = Material::AdditiveLight; // lit drops are darker than the sky and disappear
  if(b.mat.tex!=nullptr)
    b.pso = Shaders::inst().materialPipeline(b.mat, DrawCommands::Pfx, Shaders::T_Main, false);
  }

float RainFx::randf(float a, float b) {
  return std::uniform_real_distribution<float>(a,b)(rnd);
  }

float RainFx::groundAt(const Vec3& at, const DynamicWorld& physic) {
  // from the sky, so that roofs and caves stay dry
  const Vec3 from = at + Vec3(0,SkyHeight,0);
  const auto land = physic.landRay(from, SkyHeight*2);
  float      y    = land.hasCol ? land.v.y : at.y-SkyHeight;
  const auto water = physic.waterRay(Vec3(at.x,y,at.z),0);
  if(water.hasCol && water.wdepth<from.y)
    y = std::max(y,water.wdepth);
  return y;
  }

RainFx::Cell& RainFx::cellAt(int x, int z) {
  if(cells.empty())
    cells.resize(size_t(GridSize*GridSize));
  return cells[size_t((z&(GridSize-1))*GridSize + (x&(GridSize-1)))];
  }

bool RainFx::updateCell(Cell& c, int x, int z, float eyeY, const DynamicWorld& physic) {
  if(c.valid && c.x==x && c.z==z)
    return false;
  const float px = (float(x)+randf(0,1))*CellSize;
  const float pz = (float(z)+randf(0,1))*CellSize;
  c = {x,z,true,px,pz,groundAt(Vec3(px,eyeY,pz),physic),false};
  return true;
  }

int RainFx::addEave(const Cell& a, const Cell& b, float eyeY, const DynamicWorld& physic) {
  const Cell& hi = a.ground>b.ground ? a : b;
  const Cell& lo = a.ground>b.ground ? b : a;
  if(hi.ground-lo.ground<EaveHeight)
    return 0;

  // the edge is somewhere between two points
  int   rays = 0;
  float in   = 0, out = 1, top = hi.ground, bottom = lo.ground;
  for(int i=0; i<4; ++i) {
    const float m = (in+out)*0.5f;
    const float g = groundAt(Vec3(hi.px+(lo.px-hi.px)*m, eyeY, hi.pz+(lo.pz-hi.pz)*m), physic);
    ++rays;
    if(hi.ground-g<EaveHeight*0.5f) {
      in  = m;
      top = g;
      } else {
      out    = m;
      bottom = g;
      }
    }

  // a roof is hollow from below, a rock or a wall is not
  const Vec3  dir = Vec3(lo.px-hi.px,0,lo.pz-hi.pz);
  const float len = std::max(std::hypot(dir.x,dir.z),1.f);
  const Vec3  at  = Vec3(hi.px,0,hi.pz) + dir*in - dir*(12.f/len);
  const auto  sub = physic.landRay(Vec3(at.x,top-45.f,at.z), top-bottom+200.f);
  ++rays;
  if(!sub.hasCol || std::abs(sub.v.y-bottom)>100.f)
    return rays;

  Eave e;
  e.pos    = Vec3(hi.px,0,hi.pz) + dir*out;
  e.pos.y  = top-8.f;
  e.ground = bottom;
  e.rank   = randf(0.05f,1.f);
  e.wait   = randf(0,1.5f);
  e.x      = a.x;
  e.z      = a.z;
  eaves.push_back(e);
  return rays;
  }

void RainFx::findEaves(const Vec3& eye, const DynamicWorld& physic) {
  const int    r    = int(EaveRadius/CellSize);
  const size_t side = size_t(r*2+1);
  const int    cx   = int(std::floor(eye.x/CellSize)), cz = int(std::floor(eye.z/CellSize));
  int rays = 0;
  for(int i=0; i<256 && rays<EaveRays && eaves.size()<MaxEaves; ++i) {
    eaveScan = (eaveScan+1)%(side*side);
    const int x = cx-r+int(eaveScan%side), z = cz-r+int(eaveScan/side);
    auto& c = cellAt(x,z);
    if(c.valid && c.x==x && c.z==z && c.eaves)
      continue;
    auto& nx = cellAt(x+1,z);
    auto& nz = cellAt(x,z+1);
    rays += updateCell(c, x,  z,  eye.y,physic);
    rays += updateCell(nx,x+1,z,  eye.y,physic);
    rays += updateCell(nz,x,  z+1,eye.y,physic);
    c.eaves = true;
    rays += addEave(c,nx,eye.y,physic);
    rays += addEave(c,nz,eye.y,physic);
    }
  }

void RainFx::tickEaves(float t, const Vec3& eye, float weight, const DynamicWorld& physic) {
  // roofs give the water back slowly
  drip = weight>0.2f ? std::min(drip+t/8.f,1.f) : std::max(drip-t/90.f,0.f);
  if(drip<=0) {
    for(auto& c:cells)
      c.eaves = false;
    eaves.clear();
    return;
    }

  findEaves(eye,physic);
  for(size_t i=0; i<eaves.size();) {
    auto& e = eaves[i];
    if(std::abs(e.pos.x-eye.x)>EaveRadius*1.4f || std::abs(e.pos.z-eye.z)>EaveRadius*1.4f) {
      auto& c = cellAt(e.x,e.z);
      if(c.x==e.x && c.z==e.z)
        c.eaves = false; // to be found again
      eaves[i] = eaves.back();
      eaves.pop_back();
      continue;
      }
    ++i;
    if(e.fall>=0) {
      e.fall += t;
      if(e.pos.y-0.5f*Gravity*e.fall*e.fall<=e.ground) {
        e.fall = -1;
        e.wait = randf(0.2f,1.4f)*(2.f-drip);
        }
      continue;
      }
    e.wait -= t;
    if(e.wait<=0 && e.rank<=drip)
      e.fall = 0;
    }
  }

bool RainFx::spawn(Drop& d, const Vec3& eye, const DynamicWorld& physic, bool allowRay) {
  const float px  = eye.x+randf(-Radius,Radius);
  const float pz  = eye.z+randf(-Radius,Radius);
  const int   cx  = int(std::floor(px/CellSize));
  const int   cz  = int(std::floor(pz/CellSize));
  auto&       c   = cellAt(cx,cz);
  const bool  ray = !c.valid || c.x!=cx || c.z!=cz;
  if(ray && !allowRay)
    return false;
  updateCell(c,cx,cz,eye.y,physic);

  d.pos    = Vec3(c.px, eye.y+randf(Top*0.5f,Top), c.pz);
  d.ground = c.ground;
  d.active = d.ground<d.pos.y;
  d.wait   = d.active ? 0.f : randf(0.2f,0.6f);
  return ray;
  }

bool RainFx::tick(uint64_t dt, const Vec3& eye, float weight, float night, const DynamicWorld& physic) {
  const float t = float(std::min<uint64_t>(dt,100))/1000.f;

  visible = false;
  if(weight<=0 && drops.empty() && drip<=0)
    return false;

  init(drop,"SKYRAIN.TGA");

  coveredCheck -= t;
  if(coveredCheck<=0) {
    coveredCheck = 0.25f;
    covered      = groundAt(eye,physic)>eye.y+20.f;
    }

  const size_t count = size_t(float(MaxDrops)*std::clamp(weight,0.f,1.f));
  if(drops.size()<count) {
    const size_t begin = drops.size();
    drops.resize(count);
    for(size_t i=begin; i<count; ++i)
      drops[i].wait = randf(0,1); // otherwise all of them fall at once
    }

  int rays = MaxRays;
  for(size_t i=0; i<drops.size();) {
    auto& d = drops[i];
    if(d.active) {
      d.pos.y -= Speed*t;
      if(d.pos.y<=d.ground || d.pos.y<eye.y+Bottom || std::abs(d.pos.x-eye.x)>Radius+CellSize || std::abs(d.pos.z-eye.z)>Radius+CellSize) {
        d.active = false;
        d.wait   = 0;
        }
      }
    if(!d.active) {
      if(i>=count) {
        drops[i] = drops.back();
        drops.pop_back();
        continue;
        }
      d.wait -= t;
      if(d.wait<=0 && spawn(d,eye,physic,rays>0))
        --rays;
      }
    ++i;
    }

  tickEaves(t,eye,weight,physic);

  const float light = 1.f-0.75f*night;
  auto color = [light](float a) {
    const uint8_t v    = uint8_t(std::clamp(a*light,0.f,1.f)*255.f);
    const uint8_t c[4] = {v,v,v,255};
    uint32_t ret = 0;
    std::memcpy(&ret,c,4);
    return ret;
    };

  drop.cpu.clear();
  for(auto& d:drops) {
    if(!d.active)
      continue;
    PfxBucket::PfxState v;
    v.pos   = d.pos + Vec3(0,DropLength*0.5f,0);
    v.size  = Vec3(DropWidth,DropLength,0);
    v.dir   = Vec3(0,-1,0);
    // right before the camera a streak would be a thick white line
    const float dist = std::hypot(d.pos.x-eye.x, d.pos.z-eye.z);
    v.color = color(0.7f*std::clamp((dist-80.f)/520.f, 0.f, 1.f));
    v.bits0 = (1u<<1) | (2u<<4); // quad along 'dir'
    drop.cpu.push_back(v);
    }

  for(auto& e:eaves) {
    if(e.fall<0)
      continue;
    const float dist = std::hypot(e.pos.x-eye.x, e.pos.z-eye.z);
    const float len  = std::clamp(Gravity*e.fall*0.05f, 10.f, 36.f);
    PfxBucket::PfxState v;
    v.pos   = e.pos - Vec3(0,0.5f*Gravity*e.fall*e.fall,0) + Vec3(0,len*0.5f,0);
    v.size  = Vec3(DropWidth*2.6f,len,0);
    v.dir   = Vec3(0,-1,0);
    v.color = color(0.8f*std::clamp((dist-30.f)/150.f,0.f,1.f)*std::clamp((EaveRadius-dist)/400.f,0.f,1.f));
    v.bits0 = (1u<<1) | (2u<<4);
    drop.cpu.push_back(v);
    }

  visible = !drop.cpu.empty();
  return covered;
  }

void RainFx::preFrameUpdate(uint8_t fId) {
  if(!visible)
    return;
  // Fixed size: the unused tail has zero-sized quads.
  auto upload = [fId](Batch& b, size_t max) {
    b.cpu.resize(max);
    auto& gpu = b.gpu[fId];
    if(gpu.byteSize()!=max*sizeof(PfxBucket::PfxState))
      gpu = Resources::device().ssbo(BufferHeap::Upload,b.cpu); else
      gpu.update(b.cpu);
    };
  upload(drop,MaxDrops+MaxEaves+4);
  }

void RainFx::drawTranslucent(Encoder<CommandBuffer>& cmd, uint8_t fId) {
  if(!visible)
    return;
  for(auto b:{&drop}) {
    if(b->pso==nullptr || b->gpu[fId].isEmpty())
      continue;
    cmd.setBinding(PfxBucket::L_Diffuse, *b->mat.tex);
    cmd.setBinding(PfxBucket::L_Sampler, Sampler::anisotrophy());
    if(b->mat.isShadowmapRequired()) {
      cmd.setBinding(PfxBucket::L_Shadow0, *scene.shadowMap[0],Resources::shadowSampler());
      cmd.setBinding(PfxBucket::L_Shadow1, *scene.shadowMap[1],Resources::shadowSampler());
      }
    cmd.setBinding(PfxBucket::L_Scene, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(PfxBucket::L_Pfx,   b->gpu[fId]);
    cmd.setBinding(PfxBucket::L_GDepth, *scene.sceneDepth, Sampler::nearest());
    cmd.setPipeline(*b->pso);
    cmd.draw(nullptr, 0, 6, 0, b->gpu[fId].byteSize()/sizeof(PfxBucket::PfxState));
    }
  }
