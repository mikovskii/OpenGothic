#include <cassert>
#include <cstdio>

#include "graphics/commandvisibility.h"

using Cluster = DrawClusters::Cluster;

static Cluster cluster(Tempest::Vec3 pos, float r, uint16_t cmd) {
  Cluster c;
  c.pos       = pos;
  c.r         = r;
  c.commandId = cmd;
  return c;
  }

int main() {
  // identity matrix: the view is the cube from -1 to 1 on every axis
  Tempest::Matrix4x4 m;
  m.identity();
  Frustrum fr;
  fr.make(m,1,1);

  const Cluster list[] = {
    cluster({  0,0,0},  0.5f, 0), // inside
    cluster({100,0,0},  1.0f, 1), // far outside
    cluster({ 10,0,0}, 10.0f, 2), // center outside, sphere reaches the view
    cluster({100,0,0},  1.0f, 3), // the first cluster is outside,
    cluster({  0,0,0},  1.0f, 3), // the second one is visible
    cluster({  0,0,0}, -1.0f, 4), // freed cluster
    cluster({  0,0,0},  0.0f, 5), // disabled cluster
    cluster({  0,0,0},  1.0f, uint16_t(-1)), // no command
    };

  std::vector<uint8_t> vis(6);
  markVisibleCommands(vis, list, std::size(list), fr);
  assert((vis==std::vector<uint8_t>{1,0,1,1,0,0}));

  // no sun: nothing is drawn into the shadow map
  fr.clear();
  vis.assign(6,0);
  markVisibleCommands(vis, list, std::size(list), fr);
  assert((vis==std::vector<uint8_t>(6)));

  std::puts("command visibility ok");
  return 0;
  }
