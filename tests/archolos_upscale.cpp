#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <system_error>

#include <Tempest/CommandBuffer>
#include <Tempest/Device>
#include <Tempest/Encoder>
#include <Tempest/Fence>
#include <Tempest/MetalApi>
#include <Tempest/Pixmap>

using namespace Tempest;

static void check(Device& device, const Attachment& img, int r, int g, int b) {
  const Pixmap pm = device.readPixels(img);
  auto*        px = reinterpret_cast<const uint8_t*>(pm.data());
  assert(pm.w()==uint32_t(img.w()) && pm.h()==uint32_t(img.h()));
  for(size_t i=0; i<size_t(pm.w())*pm.h(); ++i) {
    assert(std::abs(px[i*4+0]-r)<=2);
    assert(std::abs(px[i*4+1]-g)<=2);
    assert(std::abs(px[i*4+2]-b)<=2);
    }
  }

// The upscaler fills the whole image and keeps the colors. Two sizes in one command buffer:
// the upscaler of the first one must stay alive until the GPU is done.
static bool run(Device& device) {
  auto a0 = device.attachment(TextureFormat::RGBA8, 192, 120), a1 = device.attachment(TextureFormat::RGBA8, 256, 160);
  auto b0 = device.attachment(TextureFormat::RGBA8, 150, 100), b1 = device.attachment(TextureFormat::RGBA8, 300, 200);

  auto cmd = device.commandBuffer();
  bool ok  = true;
  {
    auto enc = cmd.startEncoding(device);
    enc.setFramebuffer({{a0, Vec4(1.f,0.5f,0.f,1.f), Tempest::Preserve}});
    ok = enc.upscale(a0,a1) && ok;
    enc.setFramebuffer({{b0, Vec4(0.f,0.25f,1.f,1.f), Tempest::Preserve}});
    ok = enc.upscale(b0,b1) && ok;
    ok = enc.upscale(a0,a1) && ok;
  }
  auto fence = device.submit(cmd);
  fence.wait();
  if(!ok)
    return false;
  check(device,a1,255,128,0);
  check(device,b1,0,64,255);
  return true;
  }

int main() {
  try {
    MetalApi api;
    Device   device(api);
    if(!run(device)) {
      std::puts("no MetalFX, skipped");
      return 0;
      }
    }
  catch(const std::system_error& e) {
    if(e.code()!=GraphicsErrc::NoDevice)
      throw;
    std::puts("no Metal device, skipped");
    return 0;
    }
  std::puts("upscale ok");
  return 0;
  }
