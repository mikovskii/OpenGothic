#pragma once

#include <Tempest/Vec>
#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

// Finds the nearest point that passes a filter, without a look at every point.
// Same answer as a scan in order: of two points at the same distance the first one wins.
class NearestPoint final {
  public:
    static constexpr size_t npos = size_t(-1);

    void reserve(size_t n) { index.reserve(n); }
    void add(const Tempest::Vec3& pos) { index.push_back({pos,index.size()}); }
    void build() {
      std::sort(index.begin(),index.end(),[](const Record& a, const Record& b) { return a.pos.x<b.pos.x; });
      }

    template<class F>
    size_t find(const Tempest::Vec3& at, const F& filter, float qDistMax = std::numeric_limits<float>::max()) const {
      size_t ret  = npos;
      float  dist = qDistMax;
      auto   test = [&](const Record& r) {
        const float l = (r.pos-at).quadLength();
        if(l>dist || (l==dist && r.id>=ret) || l>=qDistMax)
          return;
        if(!filter(r.id))
          return;
        ret  = r.id;
        dist = l;
        };
      auto isFar = [&](const Record& r) {
        const float dx = r.pos.x-at.x;
        return dx*dx>dist;
        };

      // walk away from the start in both directions, the closer side first
      auto r = std::lower_bound(index.begin(),index.end(),at.x,[](const Record& a, float x) { return a.pos.x<x; });
      auto l = r;
      while(true) {
        const bool hasL = l!=index.begin() && !isFar(*(l-1));
        const bool hasR = r!=index.end()   && !isFar(*r);
        if(!hasL && !hasR)
          return ret;
        if(hasL && (!hasR || at.x-(l-1)->pos.x < r->pos.x-at.x))
          test(*--l); else
          test(*r++);
        }
      }

  private:
    struct Record {
      Tempest::Vec3 pos;
      size_t        id = 0;
      };
    std::vector<Record> index;
  };
