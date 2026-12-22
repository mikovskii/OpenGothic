#pragma once

#include <cstdint>
#include <string_view>

namespace MusicZone {
template<class Zones>
bool setEnabled(Zones& zones, std::string_view name, bool enabled, uint64_t& nextUpdate) {
  bool found = false;
  for(auto& zone:zones) {
    if(zone.name!=name)
      continue;
    found = true;
    if(zone.enabled!=enabled) {
      zone.enabled = enabled;
      nextUpdate = 0;
      }
    }
  return found;
  }

template<class Zones, class Zone, class Position>
Zone* select(Zones& zones, Zone* fallback, Zone* current, const Position& pos) {
  Zone* best = nullptr;
  for(auto& zone:zones) {
    if(!zone.enabled || !zone.checkPos(pos))
      continue;
    if(!best || zone.priority>best->priority ||
       (zone.priority==best->priority && best!=current))
      best = &zone;
    }
  return best ? best : fallback;
  }
}
