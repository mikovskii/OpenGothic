#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include <Tempest/Vec>

#include "game/gametime.h"

// Where the fog lies: height of the low ground and density of the fog, on a coarse grid from above.
class GroundFogMap final {
  public:
    static constexpr float    CellSize = 800; // 8 m
    static constexpr uint32_t MaxDim   = 512;

    struct Cell {
      float height  = 0;
      float density = 0; // 0 - no ground here
      };

    GroundFogMap() = default;
    GroundFogMap(const Tempest::Vec3& min, const Tempest::Vec3& max) {
      cell   = std::max({CellSize, (max.x-min.x)/float(MaxDim-2), (max.z-min.z)/float(MaxDim-2)});
      origin = Tempest::Vec2(min.x-cell, min.z-cell);
      w      = std::min(uint32_t((max.x-min.x)/cell)+3u, MaxDim);
      h      = std::min(uint32_t((max.z-min.z)/cell)+3u, MaxDim);
      top   .assign(size_t(w)*h, None);
      forest.assign(size_t(w)*h, 0.f);
      }

    // The highest surface at the middle of each cell.
    void addTriangle(const Tempest::Vec3& a, const Tempest::Vec3& b, const Tempest::Vec3& c) {
      const float det = (b.x-a.x)*(c.z-a.z) - (c.x-a.x)*(b.z-a.z);
      if(w==0 || std::abs(det)<1.f)
        return; // wall
      const auto x = range(std::min({a.x,b.x,c.x}), std::max({a.x,b.x,c.x}), origin.x, w);
      const auto z = range(std::min({a.z,b.z,c.z}), std::max({a.z,b.z,c.z}), origin.y, h);
      for(uint32_t iz=z[0]; iz<z[1]; ++iz)
        for(uint32_t ix=x[0]; ix<x[1]; ++ix) {
          const float px = origin.x + (float(ix)+0.5f)*cell - a.x;
          const float pz = origin.y + (float(iz)+0.5f)*cell - a.z;
          const float u  = (px*(c.z-a.z) - pz*(c.x-a.x))/det;
          const float v  = (pz*(b.x-a.x) - px*(b.z-a.z))/det;
          if(u<0 || v<0 || u+v>1)
            continue;
          float& t = top[iz*size_t(w)+ix];
          t = std::max(t, a.y + u*(b.y-a.y) + v*(c.y-a.y));
          }
      }

    void addTree(const Tempest::Vec3& p) {
      const int r  = 2;
      const int cx = int(std::floor((p.x-origin.x)/cell)), cz = int(std::floor((p.z-origin.y)/cell));
      for(int z=std::max(cz-r,0); z<=cz+r && z<int(h); ++z)
        for(int x=std::max(cx-r,0); x<=cx+r && x<int(w); ++x)
          forest[size_t(z)*w+size_t(x)] += 1.f/float(1+std::abs(x-cx)+std::abs(z-cz));
      }

    std::vector<Cell> build() const {
      // The lowest neighbour: neither roofs nor rocks lift the fog.
      std::vector<float> low(top.size(),None);
      each(1,[&](size_t to, size_t from) {
        if(top[from]!=None && (low[to]==None || top[from]<low[to]))
          low[to] = top[from];
        });
      const auto base = blur(low,2);
      const auto wide = blur(low,12);

      std::vector<Cell> ret(top.size());
      for(size_t i=0; i<ret.size(); ++i) {
        if(base[i]==None)
          continue;
        // fog gathers in hollows and under trees
        const float hollow = std::clamp((wide[i]-base[i])/1000.f, 0.f, 1.f);
        const float trees  = std::clamp(forest[i]/3.f, 0.f, 1.f);
        ret[i] = {base[i], 0.35f + 0.35f*hollow + 0.5f*trees};
        }
      return ret;
      }

    Tempest::Vec2 origin;
    float         cell = CellSize;
    uint32_t      w = 0, h = 0;

  private:
    static constexpr float None = -1.e30f;

    std::vector<float> top, forest;

    std::array<uint32_t,2> range(float min, float max, float from, uint32_t size) const {
      const float a = std::floor((min-from)/cell), b = std::floor((max-from)/cell)+1.f;
      return {uint32_t(std::clamp(a,0.f,float(size))), uint32_t(std::clamp(b,0.f,float(size)))};
      }

    template<class F>
    void each(int r, F&& f) const {
      for(int z=0; z<int(h); ++z)
        for(int x=0; x<int(w); ++x)
          for(int dz=std::max(z-r,0); dz<=std::min(z+r,int(h)-1); ++dz)
            for(int dx=std::max(x-r,0); dx<=std::min(x+r,int(w)-1); ++dx)
              f(size_t(z)*w+size_t(x), size_t(dz)*w+size_t(dx));
      }

    std::vector<float> blur(const std::vector<float>& src, int r) const {
      std::vector<float> sum(src.size()), cnt(src.size());
      each(r,[&](size_t to, size_t from) {
        if(src[from]!=None) {
          sum[to] += src[from];
          cnt[to] += 1;
          }
        });
      for(size_t i=0; i<sum.size(); ++i)
        sum[i] = cnt[i]>0 ? sum[i]/cnt[i] : None;
      return sum;
      }
  };

// zCZoneZFog: a box with its own fog.
struct FogZone final {
  Tempest::Vec3 min, max;
  float         range         = 0;
  float         inner         = 0; // part of the box with the full fog
  Tempest::Vec3 color;             // [0..1], sRGB
  bool          fadeOutSky    = false;
  bool          overrideColor = false;

  float weight(const Tempest::Vec3& p) const {
    const auto axis = [this](float v, float a, float b) {
      const float half = (b-a)*0.5f;
      if(half<=0)
        return 0.f;
      const float d = std::abs(v-(a+b)*0.5f)/half;
      return std::clamp((1.f-d)/std::max(1.f-inner,0.001f), 0.f, 1.f);
      };
    return std::min({axis(p.x,min.x,max.x), axis(p.y,min.y,max.y), axis(p.z,min.z,max.z)});
    }
  };

// Fog of this moment
struct FogState final {
  float         ground   = 0;       // [0..1]
  float         zone     = 0;       // extinction per centimeter
  Tempest::Vec3 color    = {1,1,1}; // of the zone
  float         colored  = 0;       // weight of the color
  float         sky      = 0;       // how much of the sky is hidden by the zone

  // Thick at dawn, thin at night, none by day; the ground steams after the rain.
  static float groundDensity(gtime time, float wetness) {
    struct Key { float hour, value; };
    static constexpr Key key[] = {{0,0.3f},{3,0.4f},{5,1},{7,1},{10,0.12f},{12,0},{18,0},{21,0.3f},{24,0.3f}};
    const float hour = float(double(time.timeInDay().toInt())/(60.0*60.0*1000.0));
    float v = key[0].value;
    for(size_t i=1; i<std::size(key); ++i)
      if(hour<=key[i].hour) {
        v = key[i-1].value + (key[i].value-key[i-1].value)*(hour-key[i-1].hour)/(key[i].hour-key[i-1].hour);
        break;
        }
    return std::min(v + 0.45f*std::clamp(wetness,0.f,1.f), 1.f);
    }

  void addZones(const std::vector<FogZone>& zones, const Tempest::Vec3& eye) {
    float sum = 0, own = 0;
    Tempest::Vec3 cl;
    zone = 0;
    sky  = 0;
    for(auto& z:zones) {
      const float w = z.weight(eye);
      if(w<=0 || z.range<=0)
        continue;
      // Zones without own sky are only a bit denser than the rest of the world, which has the range of 110 m.
      const float ext = z.fadeOutSky ? 1.5f/z.range : 0.6f*std::max(1.f/z.range-1.f/11000.f,0.f);
      zone = std::max(zone, w*ext);
      sum += w;
      if(z.fadeOutSky)
        sky = std::max(sky,w);
      if(z.overrideColor) {
        cl  += z.color*w;
        own += w;
        }
      }
    colored = sum>0 ? own/sum : 0;
    color   = own>0 ? cl*(1.f/own) : Tempest::Vec3(1,1,1);
    }
  };
