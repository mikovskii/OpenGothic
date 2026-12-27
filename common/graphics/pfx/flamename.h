#pragma once

#include <string_view>

// Particles of a real fire: torches, fireplaces, campfires (FIRE_HOT), candles (FIRE_COMPLETE_A0.TGA). Smoke and sparks don't shine.
inline bool isFlameName(std::string_view name) {
  auto upper = [](char c) { return ('a'<=c && c<='z') ? char(c-'a'+'A') : c; };
  auto find  = [&](std::string_view what, size_t from, size_t to) {
    for(size_t i=from; i<to && i+what.size()<=name.size(); ++i) {
      size_t r = 0;
      while(r<what.size() && upper(name[i+r])==what[r])
        ++r;
      if(r==what.size())
        return true;
      }
    return false;
    };
  if(!find("FIRE",0,1) && !find("TORCH",0,1))
    return false;
  for(auto i:{"SMOKE","SPARK"})
    if(find(i,0,name.size()))
      return false;
  return true;
  }
