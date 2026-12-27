#include "pfxobjects.h"

#include <Tempest/Log>
#include <cstring>

#include "graphics/sceneglobals.h"

#include "pfxbucket.h"
#include "particlefx.h"
#include "gothic.h"

using namespace Tempest;

PfxObjects::PfxObjects(WorldView& world, const SceneGlobals& scene, VisualObjects& visual)
  :world(world), scene(scene), visual(visual) {
  }

PfxObjects::~PfxObjects() {
  }

void PfxObjects::setViewerPos(const Vec3& pos) {
  viewerPos = pos;
  }

void PfxObjects::setPhysic(const DynamicWorld* p) {
  physic = p;
  }

void PfxObjects::resetTicks() {
  lastUpdate = size_t(-1);
  }

void PfxObjects::tick(uint64_t ticks) {
  static bool disabled = false;
  if(disabled)
    return;

  if(lastUpdate>ticks) {
    lastUpdate = ticks;
    return;
    }

  uint64_t dt = ticks-lastUpdate;
  if(dt==0)
    return;

  tickWind(dt);
  rays = 256;
  for(auto& i:bucket)
    i.tick(dt,viewerPos);

  for(auto& i:bucket)
    i.buildSsbo();

  lastUpdate = ticks;
  }

void PfxObjects::tickWind(uint64_t dt) {
  if(!scene.zWindEnabled || !outdoor) {
    wind = GlobalWind();
    return;
    }
  GlobalWind::Settings s;
  s.cycle       = Gothic::settingsGetF("ENGINE","zWindCycleTime");
  s.cycleVar    = Gothic::settingsGetF("ENGINE","zWindCycleTimeVar");
  s.strength    = Gothic::settingsGetF("ENGINE","zWindStrength");
  s.strengthVar = Gothic::settingsGetF("ENGINE","zWindStrengthVar");
  s.angle       = Gothic::settingsGetF("ENGINE","zWindAngleVelo");
  s.angleVar    = Gothic::settingsGetF("ENGINE","zWindAngleVeloVar");
  wind.tick(float(dt)/1000.f,s,[](){ return PfxBucket::randf(); });
  }

bool PfxObjects::isInPfxRange(const Vec3& pos) const {
  auto dp = viewerPos-pos;
  return dp.quadLength()<viewRage*viewRage;
  }

void PfxObjects::preFrameUpdate(uint8_t fId) {
  for(auto i=bucket.begin(), end = bucket.end(); i!=end; ) {
    if(i->isEmpty()) {
      i = bucket.erase(i);
      } else {
      ++i;
      }
    }

  for(auto& i:bucket)
    i.preFrameUpdate(scene, fId);
  }

void PfxObjects::drawGBuffer(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId) {
  for(auto& i:bucket)
    i.drawGBuffer(cmd, scene, fId);
  }

void PfxObjects::drawShadow(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, int layer) {
  for(auto& i:bucket)
    i.drawShadow(cmd, scene, fId, layer);
  }

void PfxObjects::drawTranslucent(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId) {
  for(auto& i:bucket)
    i.drawTranslucent(cmd, scene, fId);
  }

PfxBucket& PfxObjects::getBucket(const ParticleFx &decl) {
  for(auto& i:bucket)
    if(&i.decl==&decl)
      return i;
  bucket.emplace_back(decl,*this,scene,visual);
  return bucket.back();
  }

PfxBucket& PfxObjects::getBucket(const Material& mat, const zenkit::VirtualObject& vob) {
  Tempest::Vec2 dimension {};
  if(auto decal = dynamic_cast<const zenkit::VisualDecal*>(vob.visual.get()))
    dimension = Tempest::Vec2{decal->dimension.x, decal->dimension.y};

  for(auto& i:spriteEmit)
    if(i.pfx->visMaterial==mat &&
       i.visualCamAlign==vob.sprite_camera_facing_mode &&
       i.zBias==vob.bias &&
       i.decalDim==dimension) {
      return getBucket(*i.pfx);
      }
  spriteEmit.emplace_back();
  auto& e = spriteEmit.back();

  e.visualCamAlign = vob.sprite_camera_facing_mode;
  e.zBias          = vob.bias;
  e.decalDim       = dimension;
  e.pfx.reset(new ParticleFx(mat,vob));
  return getBucket(*e.pfx);
  }


void PfxObjects::flames(std::vector<Flame>& out, size_t max) {
  std::lock_guard<std::recursive_mutex> guard(sync);
  std::vector<Flame> all;
  for(auto& i:bucket)
    if(i.decl.isFlame)
      i.flames(all);

  const auto dist = [this](const Flame& f) { return (f.pos-viewerPos).length(); };
  std::erase_if(all,[&](const Flame& f) { return dist(f)>=viewRage; });

  // a campfire is built of several emitters, a candelabrum of several candles: one glow in the middle
  struct Group {
    Flame flame;
    Vec3  first;
    float weight = 0;
    };
  std::vector<Group> groups;
  for(auto& i:all) {
    auto g = std::find_if(groups.begin(),groups.end(),[&](const Group& g) { return (g.first-i.pos).quadLength()<100.f*100.f; });
    if(g==groups.end()) {
      groups.push_back({i,i.pos,i.size});
      continue;
      }
    const float w = i.size/(g->weight+i.size);
    g->flame.pos += (i.pos-g->flame.pos)*w;
    g->weight    += i.size;
    if(i.size>g->flame.size) {
      g->flame.size  = i.size;
      g->flame.color = i.color;
      }
    }
  std::sort(groups.begin(),groups.end(),[&](const Group& l, const Group& r) { return dist(l.flame)<dist(r.flame); });

  out.clear();
  for(auto& g:groups) {
    auto&       i = g.flame;
    const float d = dist(i);
    if(out.size()>=max)
      break;
    i.color = i.color*std::clamp((viewRage-d)/(viewRage*0.25f),0.f,1.f);
    out.push_back(i);
    }
  }
