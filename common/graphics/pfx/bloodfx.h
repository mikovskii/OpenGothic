#pragma once

#include <Tempest/CommandBuffer>
#include <Tempest/Texture2d>
#include <Tempest/Vec>

#include <cstdint>
#include <random>
#include <string_view>
#include <vector>

class SceneGlobals;

// Stains of blood, as quad marks of zCAIPlayer in Gothic 2. They are painted over the color of the surface
// before the lighting, so they are dark at night and in shadows.
class BloodFx final {
  public:
    static constexpr size_t MaxStains = 96;

    // `size` is in centimeters, `flow` is for the pools, that spread slowly.
    void add(const Tempest::Vec3& pos, const Tempest::Vec3& normal, float size, std::string_view texture, bool flow);
    void tick(uint64_t dt);
    void draw(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const SceneGlobals& scene,
              const Tempest::ZBuffer& zbuffer, const Tempest::Attachment& gbufNormal) const;

    bool isEmpty() const { return stains.empty(); }

  private:
    struct Stain {
      Tempest::Vec3             pos, normal, axis;
      float                     size = 0;
      float                     age  = 0; // seconds
      bool                      flow = false;
      const Tempest::Texture2d* tex  = nullptr;
      };

    std::vector<Stain> stains; // the oldest is the first
    std::mt19937       rnd;
  };
