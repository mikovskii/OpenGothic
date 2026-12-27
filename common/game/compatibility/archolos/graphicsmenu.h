#pragma once

#include <string_view>
#include <zenkit/addon/daedalus.hh>

namespace Archolos {

// Rows of the mod's menu for features of the original engine, that mean something else in OpenGothic:
//  "Cloud shadows" (zCloudShadowScale) controls ambient occlusion;
//  "LOD" (GAME.lod) is not used, its place is taken by anti-aliasing;
//  "Transparent water" (zFarClipAlphaFade) is not used, its place is taken by wet surfaces.
// Item is a slot of the menu with `name` and `handle`. Returns true if any row was changed.
template<class Item>
bool updateGraphicsOptions(Item* items, size_t count) {
  bool changed = false;
  for(size_t i=0; i+1<count; ++i) {
    const std::string_view name = items[i].name;
    const bool ao = name=="MENUITEM_EXT_CLOUDSHADOW" && items[i+1].name=="MENUITEM_EXT_CLOUDSHADOW_CHOICE";
    const bool aa = name=="MENUITEM_GRA_LOD"         && items[i+1].name=="MENUITEM_GRA_LOD_CHOICE";
    const bool wet = name=="MENUITEM_EXT_WATERFADE"  && items[i+1].name=="MENUITEM_EXT_WATERFADE_CHOICE";
    if(!ao && !aa && !wet)
      continue;

    auto& label  = *items[i].handle;
    auto& choice = *items[i+1].handle;
    // Windows-1251: no|yes and off|on
    const bool ru = choice.text[0]=="\xED\xE5\xF2|\xE4\xE0" || choice.text[0]=="\xEE\xF2\xEA\xEB|\xE2\xEA\xEB";
    if(ao) {
      label.text[0] = ru ? "\xC7\xE0\xF2\xE5\xED\xE5\xED\xE8\xE5" : "Ambient occlusion";
      label.text[1] = ru ? "\xCC\xFF\xE3\xEA\xE8\xE5 \xF2\xE5\xED\xE8 \xE2 \xF3\xE3\xEB\xE0\xF5 \xE8 \xEF\xEE\xE4 \xEF\xF0\xE5\xE4\xEC\xE5\xF2\xE0\xEC\xE8." : "Soft shadows in corners and under objects.";
      }
    else if(wet) {
      label.text[0] = ru ? "\xCC\xEE\xEA\xF0\xE0\xFF \xE7\xE5\xEC\xEB\xFF" : "Wet ground";
      label.text[1] = ru ? "\xC7\xE5\xEC\xEB\xFF \xF2\xE5\xEC\xED\xE5\xE5\xF2 \xE8 \xE1\xEB\xE5\xF1\xF2\xE8\xF2 \xE2 \xE4\xEE\xE6\xE4\xFC." : "The ground gets wet and glossy in the rain.";
      choice.on_chg_set_option_section = "VIDEO";
      choice.on_chg_set_option         = "wetSurfaces";
      }
    else {
      label.text[0] = ru ? "\xD1\xE3\xEB\xE0\xE6\xE8\xE2\xE0\xED\xE8\xE5" : "Anti-aliasing";
      label.text[1] = ru ? "\xD1\xE3\xEB\xE0\xE6\xE8\xE2\xE0\xE5\xF2 \xEA\xF0\xE0\xFF \xEF\xF0\xE5\xE4\xEC\xE5\xF2\xEE\xE2 \xEF\xF0\xE8 \xEF\xEE\xEB\xED\xEE\xEC \xF0\xE0\xE7\xF0\xE5\xF8\xE5\xED\xE8\xE8." : "Smooths edges of objects at full resolution.";
      choice.on_chg_set_option_section = "VIDEO";
      choice.on_chg_set_option         = "antiAliasing";
      }
    changed = true;
    }
  return changed;
  }

}
