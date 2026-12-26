#include <cassert>
#include <cstdio>
#include <system_error>
#include <vector>

#include <Tempest/Device>
#include <Tempest/MetalApi>
#include <Tempest/Pixmap>
#include <Tempest/Texture2d>

using namespace Tempest;

// Static buffers and textures are created without waiting for the GPU. The data must still be
// complete for every later command, even if the source memory is gone and many uploads are in flight.
static void run(Device& device) {
  std::vector<StorageBuffer> ssbo;
  for(uint32_t i=0; i<300; ++i) {
    std::vector<uint32_t> data(1000 + i*37);
    for(size_t r=0; r<data.size(); ++r)
      data[r] = uint32_t(r)*31u + i;
    ssbo.emplace_back(device.ssbo(data.data(), data.size()*sizeof(data[0])));
    std::fill(data.begin(), data.end(), 0xFFFFFFFF);
    }
  for(uint32_t i=0; i<ssbo.size(); ++i) {
    std::vector<uint32_t> out(1000 + i*37);
    device.readBytes(ssbo[i], out.data(), out.size()*sizeof(out[0]));
    for(size_t r=0; r<out.size(); ++r)
      assert(out[r]==uint32_t(r)*31u + i);
    }

  // a static buffer can be changed later
  const std::vector<uint32_t> patch(500, 7u);
  ssbo[3].update(patch.data(), 100*sizeof(uint32_t), patch.size()*sizeof(uint32_t));
  std::vector<uint32_t> out(1000 + 3*37);
  device.readBytes(ssbo[3], out.data(), out.size()*sizeof(out[0]));
  for(size_t r=0; r<out.size(); ++r)
    assert(out[r]==(100<=r && r<600 ? 7u : uint32_t(r)*31u + 3u));

  std::vector<Texture2d> tex;
  for(uint32_t i=0; i<100; ++i) {
    Pixmap pm(64,32,TextureFormat::RGBA8);
    auto*  px = reinterpret_cast<uint8_t*>(pm.data());
    for(uint32_t r=0; r<64*32*4; ++r)
      px[r] = uint8_t(r*7 + i);
    tex.emplace_back(device.texture(pm,false));
    }
  for(uint32_t i=0; i<tex.size(); ++i) {
    const Pixmap pm = device.readPixels(tex[i]);
    auto*        px = reinterpret_cast<const uint8_t*>(pm.data());
    for(uint32_t r=0; r<64*32*4; ++r)
      assert(px[r]==uint8_t(r*7 + i));
    }
  }

int main() {
  try {
    MetalApi api;
    Device   device(api);
    run(device);
    }
  catch(const std::system_error& e) {
    if(e.code()!=GraphicsErrc::NoDevice)
      throw;
    std::puts("no Metal device, skipped");
    return 0;
    }
  std::puts("upload ok");
  return 0;
  }
