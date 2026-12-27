#pragma once

#include <Tempest/AccelerationStructure>
#include <Tempest/DescriptorArray>
#include <Tempest/StorageBuffer>
#include <Tempest/Texture2d>

#include <map>
#include <tuple>
#include <vector>

class Material;
class StaticMesh;

class RtScene {
  public:
    RtScene();

    enum Category : uint8_t {
      None,
      Landscape,
      Static,
      Movable,
      };

    enum CullMask : uint32_t {
      CM_Opaque      = 0x1,
      CM_Transparent = 0x2,
      CM_Water       = 0x4,
      CM_Unknown     = 0x80,
      };

    struct RtObjectDesc {
      uint32_t instanceId;
      uint32_t firstPrimitive : 24;
      uint32_t bits: 8;
      };

    void notifyTlas(const Material& m, RtScene::Category cat) const;
    bool isUpdateRequired() const;

    void addInstance(const Tempest::Matrix4x4& pos, const Tempest::AccelerationStructure& blas,
                     const Material& mat, const StaticMesh& mesh, size_t firstIndex, size_t iboLength, Category cat);
    void buildTlas();

    Tempest::AccelerationStructure             tlas;

    Tempest::DescriptorArray                   tex;
    Tempest::DescriptorArray                   vbo;
    Tempest::DescriptorArray                   ibo;
    Tempest::StorageBuffer                     rtDesc;

  private:
    struct BuildBlas {
      std::vector<Tempest::RtGeometry> geom;
      std::vector<RtObjectDesc>        rtDesc;
      };

    struct GeometryId {
      const void* vbo       = nullptr;
      const void* ibo       = nullptr;
      size_t      iboOffset = 0;
      size_t      iboSize   = 0;
      bool operator == (const GeometryId&) const = default;
      };

    struct LandscapeBlas {
      Tempest::AccelerationStructure blas;
      std::vector<GeometryId>        geom; // what the structure was built from
      };

    struct Build {
      using BucketId = std::tuple<const void*,const void*,const void*>; // texture, vertices, indices
      std::map<BucketId,uint32_t>                buckets;
      std::vector<const Tempest::Texture2d*>     tex;
      std::vector<const Tempest::StorageBuffer*> vbo;
      std::vector<const Tempest::StorageBuffer*> ibo;

      std::vector<RtObjectDesc>                  rtDesc;
      std::vector<Tempest::RtInstance>           inst;

      BuildBlas                                  staticOpaque;
      BuildBlas                                  staticAt;
      };

    uint32_t aquireBucketId(const Material& mat, const StaticMesh& mesh);
    void     addInstance(BuildBlas& build, LandscapeBlas& land, Tempest::RtInstanceFlags flags);

    Build                          build;
    LandscapeBlas                  blasStaticOpaque;
    LandscapeBlas                  blasStaticAt;

    mutable bool                   needToUpdate = true;
  };

