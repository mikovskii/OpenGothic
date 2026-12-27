#pragma once

#include <Tempest/Matrix4x4>
#include <Tempest/UniformBuffer>

#include <memory>
#include <list>

#include "world/objects/pfxemitter.h"
#include "graphics/visualobjects.h"
#include "globalwind.h"

class SceneGlobals;
class ParticleFx;
class PfxBucket;
class WorldView;
class DynamicWorld;

class PfxObjects final {
  public:
    PfxObjects(WorldView& world, const SceneGlobals& scene, VisualObjects& visual);
    ~PfxObjects();

    static constexpr const float viewRage = 4000.f;

    void       setViewerPos(const Tempest::Vec3& pos);

    void       setPhysic(const DynamicWorld* physic);

    /// There is no wind in indoor worlds.
    void       setOutdoor(bool v) { outdoor = v; }

    void       resetTicks();
    void       tick(uint64_t ticks);
    bool       isInPfxRange(const Tempest::Vec3& pos) const;

    void       preFrameUpdate(uint8_t fId);

    void       drawGBuffer    (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId);
    void       drawShadow     (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, int layer);
    struct Flame {
      Tempest::Vec3 pos;
      float         size  = 0;
      Tempest::Vec3 color = {};
      float         phase = 0;
      };
    // The nearest burning fires, they fade out before the particles disappear.
    void       flames(std::vector<Flame>& out, size_t max);

    void       drawTranslucent(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId);

  private:
    struct SpriteEmitter {
      zenkit::SpriteAlignment     visualCamAlign = zenkit::SpriteAlignment::NONE;
      int32_t                     zBias          = 0;
      Tempest::Vec2               decalDim = {};
      std::unique_ptr<ParticleFx> pfx;
      };

    void                          tickWind(uint64_t dt);

    PfxBucket&                    getBucket(const ParticleFx& decl);
    PfxBucket&                    getBucket(const Material& mat, const zenkit::VirtualObject& vob);

    WorldView&                    world;
    const SceneGlobals&           scene;
    VisualObjects&                visual;
    std::recursive_mutex          sync;

    std::list<PfxBucket>          bucket;
    std::vector<SpriteEmitter>    spriteEmit;

    Tempest::Vec3                 viewerPos={};
    uint64_t                      lastUpdate=0;

    GlobalWind                    wind;
    bool                          outdoor = true;

    const DynamicWorld*           physic = nullptr;
    int                           rays   = 0; // left for collisions of particles in this frame

  friend class PfxEmitter;
  friend class PfxBucket;
  friend class TrlObjects;
  };
