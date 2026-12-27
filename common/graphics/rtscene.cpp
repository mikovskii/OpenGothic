#include "rtscene.h"

#include <Tempest/Log>

#include "graphics/mesh/submesh/staticmesh.h"

using namespace Tempest;

static bool isSupported(Material::AlphaFunc alpha, RtScene::Category cat) {
  if(cat!=RtScene::Landscape && cat!=RtScene::Static)
    return false; // not supported
  if(alpha!=Material::Solid && alpha!=Material::AlphaTest && alpha!=Material::Water)
    return false; // not supported
  return true;
  }

RtScene::RtScene() {
  }

void RtScene::notifyTlas(const Material& mat, Category cat) const {
  if(!isSupported(mat.alpha, cat))
    return;
  needToUpdate = true;
  }

bool RtScene::isUpdateRequired() const {
  return needToUpdate;
  }

uint32_t RtScene::aquireBucketId(const Material& mat, const StaticMesh& mesh) {
  const auto it = build.buckets.try_emplace(Build::BucketId(mat.tex,&mesh.vbo,&mesh.ibo), uint32_t(build.tex.size()));
  if(!it.second)
    return it.first->second;
  build.tex.push_back(mat.tex);
  build.vbo.push_back(&mesh.vbo);
  build.ibo.push_back(&mesh.ibo);
  return uint32_t(build.tex.size()-1);
  }

void RtScene::addInstance(const Matrix4x4& pos, const AccelerationStructure& blas,
                          const Material& mat, const StaticMesh& mesh, size_t firstIndex, size_t iboLength,
                          Category cat) {
  if(!isSupported(mat.alpha, cat))
    return;

  const uint32_t bucketId       = aquireBucketId(mat,mesh);
  const uint32_t firstPrimitive = uint32_t(firstIndex/3);

  RtObjectDesc desc = {};
  desc.instanceId     = bucketId;
  desc.firstPrimitive = firstPrimitive & 0x00FFFFFF; // 24 bit for primmitive + 8 for utility
  if(mat.alpha==Material::Solid)
    desc.bits |= 0x1;
  if(mat.alpha==Material::Water)
    desc.bits |= 0x2;

  RtInstance ix;
  ix.mat  = pos;
  ix.id   = uint32_t(build.rtDesc.size());
  ix.blas = &blas;
  if(mat.alpha==Material::Water)
    ix.flags = RtInstanceFlags::Opaque;
  else if(mat.alpha!=Material::Solid)
    ix.flags = RtInstanceFlags::NonOpaque;
  else
    ix.flags = RtInstanceFlags::Opaque;
  ix.flags = ix.flags | RtInstanceFlags::CullFlip;

  if(mat.alpha==Material::Solid)
    ix.mask = CullMask::CM_Opaque;
  else if(mat.alpha==Material::AlphaTest)
    ix.mask = CullMask::CM_Transparent;
  else if(mat.alpha==Material::Water)
    ix.mask = CullMask::CM_Water;
  else
    ix.mask = CullMask::CM_Unknown;

  if(mat.alpha==Material::Solid && cat==Landscape) {
    build.staticOpaque.geom  .push_back({mesh.vbo, mesh.ibo, firstIndex, iboLength});
    build.staticOpaque.rtDesc.push_back(desc);
    return;
    }
  if(mat.alpha==Material::AlphaTest && cat==Landscape) {
    build.staticAt.geom  .push_back({mesh.vbo, mesh.ibo, firstIndex, iboLength});
    build.staticAt.rtDesc.push_back(desc);
    return;
    }

  build.inst.push_back(ix);
  build.rtDesc.push_back(desc);
  }

void RtScene::addInstance(BuildBlas& ctx, LandscapeBlas& land, RtInstanceFlags flags) {
  // Any new static object rebuilds the scene, but the landscape is the same: its structure takes about 50 ms.
  std::vector<GeometryId> geom;
  geom.reserve(ctx.geom.size());
  for(auto& i:ctx.geom)
    geom.push_back({i.vbo, i.ibo, i.iboOffset, i.iboSize});
  if(geom!=land.geom) {
    Resources::recycle(std::move(land.blas));
    land.blas = Resources::device().blas(ctx.geom);
    land.geom = std::move(geom);
    }

  Tempest::RtInstance ix;
  ix.mat   = Matrix4x4::mkIdentity();
  ix.id    = uint32_t(build.rtDesc.size());
  ix.flags = ix.flags | flags;
  ix.flags = ix.flags | RtInstanceFlags::CullFlip;
  ix.blas  = &land.blas;
  build.inst.push_back(ix);

  build.rtDesc.insert(build.rtDesc.end(), ctx.rtDesc.begin(), ctx.rtDesc.end());
  }

void RtScene::buildTlas() {
  needToUpdate = false;

  addInstance(build.staticOpaque, blasStaticOpaque, Tempest::RtInstanceFlags::Opaque);
  addInstance(build.staticAt, blasStaticAt, Tempest::RtInstanceFlags::NonOpaque);

  Resources::recycle(std::move(tex));
  Resources::recycle(std::move(vbo));
  Resources::recycle(std::move(ibo));
  Resources::recycle(std::move(rtDesc));
  Resources::recycle(std::move(tlas));

  auto& device = Resources::device();
  tex    = device.descriptors(build.tex);
  vbo    = device.descriptors(build.vbo);
  ibo    = device.descriptors(build.ibo);
  rtDesc = device.ssbo(build.rtDesc);
  tlas   = device.tlas(build.inst);

  build = Build();
  }

