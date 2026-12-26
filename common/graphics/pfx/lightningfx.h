#pragma once

#include <Tempest/CommandBuffer>
#include <Tempest/StorageBuffer>
#include <Tempest/Vec>

#include <random>
#include <vector>

#include "graphics/material.h"
#include "graphics/pfx/pfxbucket.h"
#include "resources.h"

class SceneGlobals;

// Bolts in the sky during rain. Gothic 2 draws them with oCBarrier::Render: a bolt runs down the edges of the barrier mesh.
class LightningFx final {
  public:
    LightningFx(const SceneGlobals& scene);

    // Returns volume of the thunder [0..1], if a new bolt starts.
    float tick(uint64_t dt, const Tempest::Vec3& eye, bool enabled);

    void  preFrameUpdate(uint8_t fId);
    void  drawTranslucent(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId);

  private:
    enum { Sectors = 4 };

    struct Strip {
      std::vector<Tempest::Vec3> points;
      float                      age = 0; // negative before a branch starts
      };

    struct Sector {
      std::vector<uint32_t> start;
      float                 wait = 0;
      };

    void     init();
    void     addBolt(const Tempest::Vec3& eye, uint32_t start);
    void     addStrip(const Tempest::Vec3& eye, uint32_t at, uint32_t next, size_t count, float age, bool branches);
    float    randf(float a, float b);

    const SceneGlobals&                      scene;
    std::mt19937                             rnd;
    bool                                     loaded = false;

    std::vector<Tempest::Vec3>               vert;
    std::vector<std::vector<uint32_t>>       edges;
    Sector                                   sector[Sectors];

    std::vector<Strip>                       strips;
    float                                    time = 0;

    Material                                 mat;
    std::vector<const Tempest::Texture2d*>   frames;
    const Tempest::RenderPipeline*           pso = nullptr;
    std::vector<PfxBucket::PfxState>         cpu;
    Tempest::StorageBuffer                   gpu[Resources::MaxFramesInFlight];
    bool                                     visible = false;
  };
