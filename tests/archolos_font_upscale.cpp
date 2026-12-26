#include <cassert>
#include <cmath>
#include <cstdio>

#include "utils/fontupscale.h"

int main() {
  // a 6x6 square in the middle of 16x16, one row is tinted by texture compression
  constexpr uint32_t N = 16;
  std::vector<uint8_t> src(N*N*4);
  for(uint32_t y=5; y<11; ++y)
    for(uint32_t x=5; x<11; ++x) {
      auto* p = &src[(y*N+x)*4];
      p[0] = y==5 ? 255 : 230;
      p[1] = y==5 ? 190 : 200;
      p[2] = 150;
      p[3] = 255;
      }

  for(float sigma : {0.35f,0.65f})
    for(uint32_t k=1; k<=4; ++k) {
      const auto dst = upscaleFontAtlas(src.data(),N,N,k,sigma);
      assert(dst.size()==N*k*N*k*4);
      const auto at = [&](uint32_t x, uint32_t y) { return &dst[(y*N*k+x)*4]; };

      double area = 0;
      for(uint32_t y=0; y<N*k; ++y)
        for(uint32_t x=0; x<N*k; ++x) {
          area += at(x,y)[3]/255.0;
          assert(at(x,y)[3]==at(N*k-1-x,y)[3]); // letters do not move aside
          }
      area /= double(k*k);
      assert(std::abs(area-36.0)<4.0);          // strokes keep their weight

      assert(at(8*k,8*k)[3]==255);              // solid inside, clean outside
      assert(at(0,0)[3]==0 && at(3*k,8*k)[3]==0);
      const auto *top = at(8*k,5*k+k/2), *mid = at(8*k,8*k);
      assert(std::abs(int(top[0])-int(mid[0]))<=1 && std::abs(int(top[1])-int(mid[1]))<=1);
      }

  // another color is not compression noise and has to stay
  auto* red = &src[(8*N+8)*4];
  red[0] = 255; red[1] = 0; red[2] = 0;
  const auto dst = upscaleFontAtlas(src.data(),N,N,2,0.35f);
  assert(dst[(17*N*2+17)*4+1]<120);

  assert(upscaleFontAtlas(nullptr,N,N,2,0.35f).empty());
  assert(upscaleFontAtlas(src.data(),N,N,0,0.35f).empty());
  std::puts("font upscale: ok");
  }
