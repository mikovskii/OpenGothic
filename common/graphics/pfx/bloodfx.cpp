#include "bloodfx.h"

#include <algorithm>
#include <cmath>

#include "graphics/sceneglobals.h"
#include "graphics/shaders.h"
#include "resources.h"

using namespace Tempest;

static const float LifeTime    = 180.f; // seconds
static const float FadeTime    = 30.f;
static const float SplashTime  = 0.12f;
static const float SpreadTime  = 5.f;
static const float HalfHeight  = 30.f;  // of the box around the stain, for uneven ground
static const float MaxDistance = 6000.f;

void BloodFx::addMark(const Vec3& pos, const Vec3& normal, float size, const Texture2d* texture, Kind kind, float lifeTime) {
  if(texture==nullptr || size<=0 || lifeTime<=0 || normal.quadLength()<0.5f)
    return;
  // many particles hit one place
  for(auto& i:stains)
    if(i.tex==texture && i.age<0.25f*i.life && (i.pos-pos).quadLength()<0.16f*size*size)
      return;
  Stain s;
  s.tex    = texture;
  s.pos    = pos;
  s.normal = normal;
  s.size   = size;
  s.kind   = kind;
  s.life   = lifeTime;
  push(s);
  }

void BloodFx::add(const Vec3& pos, const Vec3& normal, float size, std::string_view texture, bool flow) {
  Stain s;
  s.tex = Resources::loadTexture(texture);
  if(s.tex==nullptr)
    return;

  s.pos    = pos;
  s.normal = normal;
  s.size   = size;
  s.flow   = flow;
  s.life   = LifeTime;
  push(s);
  }

void BloodFx::push(Stain s) {
  const float a    = std::uniform_real_distribution<float>(0.f,float(2*M_PI))(rnd);
  const Vec3  side = std::abs(s.normal.y)>0.7f ? Vec3(1,0,0) : Vec3(0,1,0);
  const Vec3  u    = Vec3::normalize(Vec3::crossProduct(side,s.normal));
  const Vec3  v    = Vec3::crossProduct(s.normal,u);
  s.axis = u*std::cos(a) + v*std::sin(a);

  if(stains.size()>=MaxStains) {
    // short marks of particles are many, they must not push out the blood
    auto old = std::find_if(stains.begin(),stains.end(),[](const Stain& i){ return i.kind==Blend || i.kind==Add; });
    stains.erase(old!=stains.end() ? old : stains.begin());
    }
  stains.push_back(s);
  }

void BloodFx::tick(uint64_t dt) {
  for(auto& i:stains)
    i.age += float(dt)/1000.f;
  std::erase_if(stains, [](const Stain& s) { return s.age>=s.life; });
  }

void BloodFx::draw(Encoder<CommandBuffer>& cmd, const SceneGlobals& scene,
                   const ZBuffer& zbuffer, const Attachment& gbufNormal) const {
  struct Push {
    Vec3  pos;
    float size   = 0;
    Vec3  axis;
    float alpha  = 0;
    Vec3  normal;
    float height = 0;
    float kind   = 0;
    float pad[3] = {};
    } push;

  for(auto& i:stains) {
    if((i.pos-scene.originLwc).length()>MaxDistance || !scene.frustrum[SceneGlobals::V_Main].testPoint(i.pos,i.size+HalfHeight))
      continue;
    const float grow = i.kind!=Blood ? 1.f : i.flow ? 0.45f+0.55f*std::sqrt(std::min(i.age/SpreadTime,1.f)) : 0.6f+0.4f*std::min(i.age/SplashTime,1.f);
    push.pos    = i.pos;
    push.size   = i.size*grow;
    push.axis   = i.axis;
    push.alpha  = std::min((i.life-i.age)/(i.kind==Blood ? FadeTime : i.life),1.f);
    push.kind   = float(i.kind);
    push.normal = i.normal;
    push.height = HalfHeight;

    // The alpha of the attachment has flags of the surface and must stay the same, so there is no usual blending:
    // the first pass hides the surface, the second one adds the stain.
    for(auto pso:{&Shaders::inst().bloodMask, &Shaders::inst().blood}) {
      if((i.kind==Multiply && pso==&Shaders::inst().blood) || (i.kind==Add && pso==&Shaders::inst().bloodMask))
        continue;
      cmd.setPushData(push);
      cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
      cmd.setBinding(1, zbuffer,    Sampler::nearest(ClampMode::ClampToEdge));
      cmd.setBinding(2, gbufNormal, Sampler::nearest(ClampMode::ClampToEdge));
      cmd.setBinding(3, *i.tex,     Sampler::trillinear(ClampMode::ClampToEdge));
      cmd.setPipeline(*pso);
      cmd.draw(nullptr, 0, 36);
      }
    }
  }
