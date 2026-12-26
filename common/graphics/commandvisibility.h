#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "graphics/drawclusters.h"
#include "graphics/dynamic/frustrum.h"

// Repeats the frustum test of visibility_pass.comp on the CPU. A command that gets no mark
// has no visible clusters, so its indirect draw would have zero instances.
inline void markVisibleCommands(std::vector<uint8_t>& visible, const DrawClusters::Cluster* clusters, size_t count,
                                const Frustrum& frustrum) {
  for(size_t i=0; i<count; ++i) {
    const auto& c = clusters[i];
    if(c.r<=0.f || c.commandId>=visible.size() || visible[c.commandId]!=0)
      continue;
    // The margin covers rounding differences between CPU and GPU.
    const float size = std::max({std::abs(c.pos.x), std::abs(c.pos.y), std::abs(c.pos.z), c.r});
    if(frustrum.testPoint(c.pos, c.r + 1.f + size*1e-5f))
      visible[c.commandId] = 1;
    }
  }
