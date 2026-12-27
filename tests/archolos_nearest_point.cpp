#include <cassert>
#include <cstdio>
#include <random>

#include "world/nearestpoint.h"

using Tempest::Vec3;

int main() {
  std::mt19937 rnd(1);
  // whole numbers in a small range give many equal coordinates and equal distances
  for(int range : {3,20,5000})
    for(size_t count : {0,1,2,50,2000}) {
      std::uniform_int_distribution<int> d(-range,range);
      auto vec = [&]() { return Vec3(float(d(rnd)),float(d(rnd)),float(d(rnd))); };

      std::vector<Vec3> pts;
      NearestPoint      index;
      for(size_t i=0; i<count; ++i) {
        pts.push_back(vec());
        index.add(pts.back());
        }
      index.build();

      for(int q=0; q<300; ++q) {
        const auto   at  = q%10==0 ? vec()*3.f : vec();
        const size_t mod = size_t(q%4)*7 + 1; // from "every point fits" to "few points fit"
        auto filter = [&](size_t i) { return i%mod==0 && q%50!=49; };

        size_t ret  = NearestPoint::npos;
        float  dist = std::numeric_limits<float>::max();
        for(size_t i=0; i<pts.size(); ++i) {
          const float l = (pts[i]-at).quadLength();
          if(l<dist && filter(i)) {
            ret  = i;
            dist = l;
            }
          }
        assert(index.find(at,filter)==ret);
        // a limit leaves out points at this distance and farther
        const float limit = float(range*range)*0.25f;
        assert(index.find(at,filter,limit)==(dist<limit ? ret : NearestPoint::npos));
        }
      }
  std::puts("nearest point ok");
  return 0;
  }
