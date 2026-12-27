#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "graphics/pfx/flamename.h"

int main() {
  for(auto i:{"FIRE.PFX","FIRE_MEDIUM.PFX","fire_medium","TORCH","TORCH.PFX","FIRE_FIRETOWER.PFX","FIRE_HOT.PFX","FIRE_COMPLETE_A0.TGA"})
    assert(isFlameName(i));
  for(auto i:{"FIRE_SMOKE.PFX","FIRE_SPARKS.PFX","TORCH_SMOKE.PFX","FIRE_SMOKE_FIRETOWER.PFX","COALGLOW.PFX","GROUNDFOG1_OUTDOOR_MID.PFX","MFX_FIREBOLT_CAST","FIR",""})
    assert(!isFlameName(i));
  std::puts("flame name ok");
  return 0;
  }
