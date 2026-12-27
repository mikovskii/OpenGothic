#include "lightningfx.h"

#include <Tempest/Log>

#include <algorithm>
#include <cmath>
#include <cstring>

#include <zenkit/Mesh.hh>
#include <zenkit/Stream.hh>

#include "graphics/sceneglobals.h"
#include "graphics/shaders.h"

using namespace Tempest;

// Numbers of oCBarrier in Gothic2.exe
static const Vec3   Center       = {-5008.4f,-10500.f,-5597.02f};
static const float  StartHeight  = 35000.f;
static const float  Pull         = 4000.f;           // towards the center
static const size_t BoltPoints   = 11;
static const float  Cooldown[]   = {16.f,12.f,28.f,4.f};
static const float  Chance       = 0.06f;            // per second: 0.001 per frame at 60 fps
static const float  MaxVolume    = 0.4f;
static const float  GrowTime     = 0.18f;
static const float  Width        = 2000.f;
static const float  TexLength    = Width*2.f;        // the texture is 128x256

static const float  FadeTime     = 0.25f;
static const size_t MaxSegments  = 512;

LightningFx::LightningFx(const SceneGlobals& scene) : scene(scene), rnd(std::random_device{}()) {
  }

float LightningFx::randf(float a, float b) {
  return std::uniform_real_distribution<float>(a,b)(rnd);
  }

void LightningFx::init() {
  loaded = true;

  frames = Resources::loadTextureAnim("THUNDER_A0.TGA");
  auto data = Resources::getFileData("MAGICFRONTIER_OUT.MSH");
  if(frames.empty() || data.empty()) {
    Log::e("unable to load lightning");
    return;
    }

  zenkit::Mesh mesh;
  auto rd = zenkit::Read::from(reinterpret_cast<const std::byte*>(data.data()),data.size());
  mesh.load(rd.get(),false);

  for(auto& v:mesh.vertices)
    vert.emplace_back(v.x,v.y,v.z);
  edges.resize(vert.size());
  auto link = [this](uint32_t a, uint32_t b) {
    if(a==b || a>=vert.size() || b>=vert.size())
      return;
    for(auto [x,y]:{std::pair(a,b),std::pair(b,a)})
      if(std::find(edges[x].begin(),edges[x].end(),y)==edges[x].end())
        edges[x].push_back(y);
    };
  auto& id = mesh.polygon_vertex_indices;
  for(auto& p:mesh.geometry)
    for(size_t i=0; i<p.index_count; ++i)
      link(id[p.index_offset+i],id[p.index_offset+(i+1)%p.index_count]);
  for(uint32_t i=0; i<vert.size(); ++i)
    if(vert[i].y>StartHeight && !edges[i].empty())
      sector[(vert[i].x<Center.x ? 0 : 1) + (vert[i].z<Center.z ? 0 : 2)].start.push_back(i);

  mat.tex   = frames[0];
  mat.alpha = Material::AdditiveLight;
  pso       = Shaders::inst().materialPipeline(mat, DrawCommands::Pfx, Shaders::T_Main, false);
  }

void LightningFx::addStrip(const Vec3& eye, uint32_t at, uint32_t next, size_t count, float age, bool branches) {
  // The mesh stands around the valley of mines, here it follows the camera.
  auto place = [&](uint32_t i) {
    auto dir = Center-vert[i];
    auto ret = vert[i] + dir*(Pull/dir.length());
    return ret + Vec3(eye.x-Center.x,0,eye.z-Center.z);
    };

  Strip s;
  s.age = age;
  s.points.push_back(place(at));
  size_t numBranches = 0;
  for(size_t i=1; i<count; ++i) {
    if(next!=uint32_t(-1)) {
      at   = next;
      next = uint32_t(-1);
      } else {
      // two lowest neighbours
      uint32_t low[2] = {at,at};
      for(auto e:edges[at]) {
        if(vert[e].y<vert[low[0]].y) {
          low[1] = low[0];
          low[0] = e;
          }
        else if(vert[e].y<vert[low[1]].y) {
          low[1] = e;
          }
        }
      if(low[0]==at)
        break;
      if(i==1 || low[1]==at)
        low[1] = low[0];
      const uint32_t side = rnd()&1;
      if(branches && low[0]!=low[1] && numBranches<3 && (rnd()&3)==0) {
        ++numBranches;
        addStrip(eye,at,low[1-side],size_t(randf(3,float(BoltPoints)-1)),age-GrowTime*float(i-1)/float(BoltPoints-1),false);
        }
      at = low[side];
      }
    s.points.push_back(place(at));
    }
  if(s.points.size()>1)
    strips.push_back(std::move(s));
  }

void LightningFx::addBolt(const Vec3& eye, uint32_t start) {
  addStrip(eye,start,uint32_t(-1),BoltPoints,0,true);
  }

float LightningFx::tick(uint64_t dt, const Vec3& eye, bool enabled) {
  const float t = float(std::min<uint64_t>(dt,100))/1000.f;

  visible = false;
  for(auto& s:sector)
    s.wait -= t;
  if(!enabled && strips.empty())
    return 0;
  if(!loaded)
    init();
  if(pso==nullptr)
    return 0;

  float volume = 0;
  for(size_t i=0; enabled && i<Sectors; ++i) {
    auto& s = sector[i];
    if(s.wait>0 || s.start.empty() || randf(0,1)>=Chance*t)
      continue;
    s.wait = Cooldown[i];
    addBolt(eye,s.start[rnd()%s.start.size()]);
    // every fifth is silent
    if(randf(0,1)>=0.2f)
      volume = std::max(volume,randf(0,MaxVolume));
    }

  time += t;
  cpu.clear();
  auto color = [](float a) {
    const uint8_t v    = uint8_t(std::clamp(a,0.f,1.f)*255.f);
    const uint8_t c[4] = {v,v,v,255};
    uint32_t ret = 0;
    std::memcpy(&ret,c,4);
    return ret;
    };
  for(size_t i=0; i<strips.size();) {
    auto& s = strips[i];
    s.age += t;
    bool  alive = false;
    float v0    = 0;
    auto light = [&](size_t p) {
      const float a = s.age - GrowTime*float(p)/float(BoltPoints-1);
      if(a<FadeTime)
        alive = true;
      return a<0 ? 0.f : std::max(0.f,1.f-a/FadeTime);
      };
    for(size_t p=0; p+1<s.points.size(); ++p) {
      const Vec3  dir = s.points[p+1]-s.points[p];
      const float uv  = v0;
      v0 += dir.length()/TexLength;
      const float a = light(p), b = light(p+1);
      if(s.age<GrowTime*float(p+1)/float(BoltPoints-1) || (a<=0 && b<=0))
        continue;
      PfxBucket::PfxState v;
      v.pos    = s.points[p];
      v.dir    = dir;
      v.size   = Vec3(Width,uv,v0);
      v.color  = color(a);
      v.colorB = color(b);
      v.bits0  = 1u<<3; // trail
      cpu.push_back(v);
      }
    if(!alive) {
      strips[i] = std::move(strips.back());
      strips.pop_back();
      continue;
      }
    ++i;
    }
  visible = !cpu.empty();
  return volume;
  }

void LightningFx::preFrameUpdate(uint8_t fId) {
  if(!visible)
    return;
  // Fixed size: the unused tail has zero-sized quads.
  cpu.resize(MaxSegments);
  auto& buf = gpu[fId];
  if(buf.byteSize()!=cpu.size()*sizeof(cpu[0]))
    buf = Resources::device().ssbo(BufferHeap::Upload,cpu); else
    buf.update(cpu);
  }

void LightningFx::drawTranslucent(Encoder<CommandBuffer>& cmd, uint8_t fId) {
  if(!visible || gpu[fId].isEmpty())
    return;
  cmd.setBinding(PfxBucket::L_Diffuse, *frames[size_t(time*20.f)%frames.size()]);
  cmd.setBinding(PfxBucket::L_Sampler, Sampler::anisotrophy());
  if(mat.isShadowmapRequired()) {
    cmd.setBinding(PfxBucket::L_Shadow0, *scene.shadowMap[0],Resources::shadowSampler());
    cmd.setBinding(PfxBucket::L_Shadow1, *scene.shadowMap[1],Resources::shadowSampler());
    }
  cmd.setBinding(PfxBucket::L_Scene, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(PfxBucket::L_Pfx,   gpu[fId]);
  cmd.setBinding(PfxBucket::L_GDepth, *scene.sceneDepth, Sampler::nearest());
  cmd.setPipeline(*pso);
  cmd.draw(nullptr, 0, 6, 0, MaxSegments);
  }
