#pragma once

#include <Tempest/CommandBuffer>
#include <Tempest/StorageBuffer>
#include <Tempest/Vec>

#include <random>
#include <vector>

#include "graphics/material.h"
#include "graphics/pfx/pfxbucket.h"
#include "resources.h"

class DynamicWorld;
class SceneGlobals;

// Falling drops around the camera, as zCOutdoorRainFX in Gothic 2. Splashes of the original are replaced
// by the rings of wet_surface.frag.
class RainFx final {
  public:
    RainFx(const SceneGlobals& scene);

    // Returns true, if there is a roof over the camera.
    bool tick(uint64_t dt, const Tempest::Vec3& eye, float weight, float night, const DynamicWorld& physic);

    void preFrameUpdate(uint8_t fId);
    void drawTranslucent(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId);

  private:
    // Rays from the sky are slow in towns, so drops fall on remembered points.
    struct Cell {
      int   x = 0, z = 0;
      bool  valid = false;
      float px = 0, pz = 0;
      float ground = 0;
      };

    struct Drop {
      Tempest::Vec3 pos;
      float         ground = 0;
      float         wait   = 0; // seconds till the next try
      bool          active = false;
      };

    struct Batch {
      Material                           mat;
      const Tempest::RenderPipeline*     pso = nullptr;
      std::vector<PfxBucket::PfxState>   cpu;
      Tempest::StorageBuffer             gpu[Resources::MaxFramesInFlight];
      };

    static float groundAt(const Tempest::Vec3& at, const DynamicWorld& physic);
    bool         spawn(Drop& d, const Tempest::Vec3& eye, const DynamicWorld& physic, bool allowRay);
    float        randf(float a, float b);
    void         init(Batch& b, std::string_view tex);

    const SceneGlobals& scene;
    std::mt19937        rnd;

    std::vector<Cell>   cells;
    std::vector<Drop>   drops;
    bool                visible = false;

    bool                covered      = false;
    float               coveredCheck = 0;

    Batch               drop;
  };
