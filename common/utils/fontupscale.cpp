#include "fontupscale.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {

constexpr int   Radius = 3;             // source pixels on each side
constexpr int   Taps   = 2*Radius+1;
constexpr float Edge   = 0.48f;         // coverage where the outline goes
constexpr float Tint   = 48.f;
constexpr float Soft   = 0.18f;         // half-width of the antialiased edge

using Kernel = std::array<float,Taps>;

float cubic(float x) {
  x = std::abs(x);
  if(x<1.f)
    return ((1.5f*x-2.5f)*x)*x+1.f;
  if(x<2.f)
    return ((-0.5f*x+2.5f)*x-4.f)*x+2.f;
  return 0.f;
  }

// Cubic interpolation blurred by a small gaussian
float weight(float x, float sigma) {
  float ret=0, sum=0;
  for(int i=-8; i<=8; ++i) {
    const float t = float(i)*sigma*2.5f/8.f;
    const float g = std::exp(-t*t/(2.f*sigma*sigma));
    ret += g*cubic(x-t);
    sum += g;
    }
  return ret/sum;
  }

// One kernel per position inside of a source pixel, relative to that pixel
std::vector<Kernel> makeKernels(uint32_t scale, float sigma) {
  std::vector<Kernel> ret(scale);
  for(uint32_t p=0; p<scale; ++p) {
    const float at  = (float(p)+0.5f)/float(scale)-0.5f;
    float       sum = 0;
    for(int i=0; i<Taps; ++i) {
      ret[p][size_t(i)] = weight(float(i-Radius)-at,sigma);
      sum += ret[p][size_t(i)];
      }
    for(auto& i:ret[p])
      i /= sum;
    }
  return ret;
  }

}

std::vector<uint8_t> upscaleFontAtlas(const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t scale, float sigma) {
  if(rgba==nullptr || w==0 || h==0 || scale==0)
    return {};
  const auto   kernels = makeKernels(scale,sigma);
  const size_t dw      = size_t(w)*scale;
  const size_t dh      = size_t(h)*scale;

  // Transparent texels have no meaningful color, so filter premultiplied values.
  std::array<double,4> sum = {};
  for(size_t i=0; i<size_t(w)*h; ++i) {
    const double a = double(rgba[i*4+3])/255.0;
    for(size_t c=0; c<3; ++c)
      sum[c] += double(rgba[i*4+c])*a;
    sum[3] += a;
    }
  std::array<float,3> ink = {};
  for(size_t c=0; c<3; ++c)
    ink[c] = float(sum[c]/std::max(sum[3],1.0));

  std::vector<float> src(size_t(w)*h*4);
  for(size_t i=0; i<size_t(w)*h; ++i) {
    const float a = float(rgba[i*4+3])/255.f;
    bool noise = true; // letters have one color, texture compression tints parts of them
    for(size_t c=0; c<3; ++c)
      noise = noise && std::abs(float(rgba[i*4+c])-ink[c])<Tint;
    for(size_t c=0; c<3; ++c)
      src[i*4+c] = (noise ? ink[c] : float(rgba[i*4+c]))*a;
    src[i*4+3] = a;
    }

  std::vector<float> rows(dw*h*4);
  for(size_t y=0; y<h; ++y)
    for(size_t x=0; x<dw; ++x) {
      const auto& k   = kernels[x%scale];
      float*      out = &rows[(y*dw+x)*4];
      for(int i=0; i<Taps; ++i) {
        const int    sx = std::clamp(int(x/scale)+i-Radius,0,int(w)-1);
        const float* in = &src[(y*w+size_t(sx))*4];
        for(size_t c=0; c<4; ++c)
          out[c] += in[c]*k[size_t(i)];
        }
      }

  std::vector<uint8_t> ret(dw*dh*4);
  std::vector<float>   line(dw*4);
  for(size_t y=0; y<dh; ++y) {
    const auto& k = kernels[y%scale];
    std::fill(line.begin(),line.end(),0.f);
    for(int i=0; i<Taps; ++i) {
      const int    sy = std::clamp(int(y/scale)+i-Radius,0,int(h)-1);
      const float* in = &rows[size_t(sy)*dw*4];
      const float  f  = k[size_t(i)];
      for(size_t x=0; x<line.size(); ++x)
        line[x] += in[x]*f;
      }
    for(size_t x=0; x<dw; ++x) {
      const float a = line[x*4+3];
      if(a<=0.01f)
        continue;
      const float t   = std::clamp((a-(Edge-Soft))/(2.f*Soft),0.f,1.f);
      uint8_t*    out = &ret[(y*dw+x)*4];
      for(size_t c=0; c<3; ++c)
        out[c] = uint8_t(std::clamp(line[x*4+c]/a,0.f,255.f)+0.5f);
      out[3] = uint8_t(t*t*(3.f-2.f*t)*255.f+0.5f);
      }
    }
  return ret;
  }
